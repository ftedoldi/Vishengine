#include "Game.h"

#include "Camera/CameraFactory.h"
#include "Components/Camera/ActiveCameraTag.h"
#include "Components/Lights/DirectionalLight.h"
#include "Components/Lights/PointLight.h"
#include "Components/Name.h"
#include "Components/RenderingComponents.h"
#include "Components/Transforms/RelativeTransform.h"
#include "LightFactory.h"
#include "Log.h"
#include "ModelLoader.h"
#include "Platform/Framebuffer.h"
#include "Platform/Paths.h"
#include "Platform/Time.h"
#include "RegistryBindings.h"
#include "Resources/DebugDrawSettings.h"
#include "Resources/EditorCameraCapture.h"
#include "Resources/FrameTime.h"
#include "Resources/InputState.h"
#include "Resources/ScenePanelInputState.h"
#include "Resources/TransformChanges.h"
#include "Resources/ViewportSizes.h"
#include "ScopedTimer.h"
#include "Systems/CameraProjectionUpdaterSystem.h"
#include "Systems/CameraSystem.h"
#include "Systems/DestroyDeadSystem.h"
#include "Systems/DestroyEventsSystem.h"
#include "Systems/DirectionalLightSystem.h"
#include "Systems/EditorCameraMoveSystem.h"
#include "Systems/PickRequestSystem.h"
#include "Systems/PickSelectionSystem.h"
#include "Systems/SpatialSystem.h"

#include <glm/gtc/quaternion.hpp>

#include <filesystem>

Game::Game(const std::filesystem::path& modelPath) {
    _initWindow();
    _initResources();
    _initRenderer();
    _initSystems();
    _loadScene(modelPath);
    _initEditor();
}

void Game::_initWindow() {
    _window = std::make_unique<Window>(_dispatcher);
    _window->Initialize();
}

void Game::_initResources() {
    auto& context{_registry.ctx()};
    context.emplace<FrameTime>();
    context.emplace<InputState>();
    context.emplace<EditorCameraCapture>();
    context.emplace<ScenePanelInputState>();
    context.emplace<ViewportSizes>();
    context.emplace<DebugDrawSettings>();
    context.emplace<TransformChanges>();
    RegistryBindings::ConnectOctree(_registry);
}

void Game::_initRenderer() {
    const std::string shadersBasePath{Paths::GetShadersDirectory().string() + "/"};

    _framebuffersController = std::make_unique<FramebuffersController>();

    const auto makeViewportColorFramebuffer{[&] {
        FramebufferSpec spec{};
        spec.Width = _window->GetWidth();
        spec.Height = _window->GetHeight();
        spec.ColorAttachments.push_back(AttachmentSpec{
            .Format = AttachmentFormat::RGB8,
            .Storage = AttachmentStorage::Texture});
        spec.DepthAttachment = AttachmentSpec{
            .Format = AttachmentFormat::Depth24Stencil8,
            .Storage = AttachmentStorage::Renderbuffer};
        return std::make_unique<Framebuffer>(std::move(spec));
    }};
    _framebuffersController->AddFramebuffer(FramebufferID::Main, makeViewportColorFramebuffer());
    _framebuffersController->AddFramebuffer(FramebufferID::FrustumDebugView, makeViewportColorFramebuffer());

    FramebufferSpec shadowSpec{};
    shadowSpec.Width = 1024;
    shadowSpec.Height = 1024;
    shadowSpec.DepthAttachment = AttachmentSpec{
        .Format = AttachmentFormat::Depth32F,
        .Storage = AttachmentStorage::Texture,
        .MinFilter = TextureFilter::Linear,
        .MagFilter = TextureFilter::Linear,
        .WrapS = TextureWrap::ClampToEdge,
        .WrapT = TextureWrap::ClampToEdge};
    shadowSpec.ResizableWithViewport = false;
    _framebuffersController->AddFramebuffer(FramebufferID::Shadow, std::make_unique<Framebuffer>(std::move(shadowSpec)));

    _shadersController = std::make_unique<ShadersController>();
    auto litShader{std::make_unique<Shader>(shadersBasePath + "vertex.glsl", shadersBasePath + "fragment.glsl")};
    _shadersController->AddShader(ShaderID::Standard, std::move(litShader));

    auto shadowShader{std::make_unique<Shader>(shadersBasePath + "ShadowVertex.glsl", shadersBasePath + "EmptyFrag.glsl")};
    _shadersController->AddShader(ShaderID::Shadow, std::move(shadowShader));

    auto frustumDebugShader{std::make_unique<Shader>(shadersBasePath + "debug_vertex.glsl", shadersBasePath + "debug_fragment.glsl")};
    _shadersController->AddShader(ShaderID::FrustumDebug, std::move(frustumDebugShader));

    auto instanceCullingShader{std::make_unique<Shader>(shadersBasePath + "CullInstances.glsl")};
    _shadersController->AddShader(ShaderID::InstanceCulling, std::move(instanceCullingShader));

    auto pickingShader{std::make_unique<Shader>(shadersBasePath + "PickingVertex.glsl", shadersBasePath + "PickingFragment.glsl")};
    _shadersController->AddShader(ShaderID::Picking, std::move(pickingShader));

    _meshController = std::make_unique<MeshController>(_registry);
    _materialController = std::make_unique<MaterialController>();
    _rendererSystem = std::make_unique<RendererSystem>(_registry, _materialController.get(), _meshController.get(), _shadersController.get(), _framebuffersController.get());
}

void Game::_initSystems() {
    const auto editorCamera{CameraFactory::CreateEditorCamera(
        _registry,
        glm::vec3{0., 0., 0.},
        45.,
        static_cast<float>(_window->GetWidth()) / static_cast<float>(_window->GetHeight()),
        0.1,
        300.,
        CameraType::Perspective)};
    _registry.emplace<ActiveCameraTag>(editorCamera);

    // Promote the editor camera into the main view: it now owns the framebuffer
    // and shader binding for the scene pass.
    const auto editorCameraRenderTargetEntity{_registry.create()};
    auto& editorCameraRenderTarget{_registry.emplace<RenderTarget>(editorCameraRenderTargetEntity)};
    editorCameraRenderTarget.Viewpoint = editorCamera;
    editorCameraRenderTarget.FramebufferHandle = FramebufferID::Main;
    std::bitset<32> layers{};
    layers.set(static_cast<size_t>(RenderLayer::SceneMeshes));
    layers.set(static_cast<size_t>(RenderLayer::DebugPickingRay));
    const RenderPass editorCameraRenderPass{.ShaderHandle = ShaderID::Standard, .LayersMask = {layers}};
    editorCameraRenderTarget.Passes.push_back(editorCameraRenderPass);
    _registry.emplace<LitPassTag>(editorCameraRenderTargetEntity);

    _transformSystem = std::make_unique<TransformSystem>(&_threadPool);
}

void Game::_loadScene(const std::filesystem::path& modelPath) {
    const std::filesystem::path defaultScenePath{Paths::GetAssetsDirectory() / "Default" / "DefaultScene.gltf"};

    ModelLoader modelLoader{_registry, _meshController.get(), _materialController.get()};
    bool isSceneLoaded{false};
    if (!modelPath.empty()) {
        isSceneLoaded = modelLoader.ImportModel(modelPath);
        if (!isSceneLoaded) {
            Log::Warning("Falling back to the default scene: {}", Paths::ToUtf8(defaultScenePath));
        }
    }
    if (!isSceneLoaded && !modelLoader.ImportModel(defaultScenePath)) {
        Log::Error("Could not load the default scene, starting with an empty scene.");
    }
    _transformSystem->Init(_registry);
    SpatialSystem::Init(_registry);
    _addLight();
}

void Game::_initEditor() {
    _dispatcher.sink<EditorEvents::ImportModelRequestedEvent>().connect<&Game::_onImportModelRequested>(this);
    _dispatcher.sink<WindowsEvents::MousePressedEvent>().connect<&Game::_onMousePressed>(this);
    _inputManager = std::make_unique<InputManager>(_window->GetGLFWWindow());
    _guiDrawer = std::make_unique<GUIDrawer>(_window->GetGLFWWindow(), _framebuffersController.get(), Paths::GetAssetsDirectory());
}

void Game::Update() {
    // Keep drawing while the window is being resized (the event loop is blocked meanwhile on some platforms).
    _window->SetRefreshCallback([this] { _renderFrame(); });

    while (!_window->ShouldWindowClose()) {
        glfwPollEvents();

        // Nothing is visible while minimized: sleep until something happens instead of spinning.
        if (_window->IsMinimized()) {
            glfwWaitEvents();
            continue;
        }

        _renderFrame();
    }

    _window->SetRefreshCallback({});
}

void Game::_renderFrame() {
    if (_isRenderingFrame || _window->IsMinimized()) {
        return;
    }
    _isRenderingFrame = true;

    _tick();

    _isRenderingFrame = false;
}

void Game::_tick() {
    // ---- Sync point: what happened outside of the systems since the last frame becomes data.
    // The events of the window and of the editor are delivered: they may create entities.
    _dispatcher.update();
    Time::UpdateDeltaTime();
    _registry.ctx().get<FrameTime>().DeltaSeconds = Time::GetDeltaTime();
    _registry.ctx().get<InputState>() = _inputManager->Update();

    // ---- Phase 1: input.
    // Before everything that writes ViewTransform and Projection: the user clicked on what the last frame drew.
    { PROFILE_SCOPE("Pick Request"); PickRequestSystem::Update(_registry); }
    // writes: FlySpeed, RelativeTransform, TransformDirtyFlag
    { PROFILE_SCOPE("EditorCam");    EditorCameraMoveSystem::Update(_registry); }

    // ---- Phase 2: simulation.
    // After EditorCam: TransformDirtyFlag. writes: WorldTransform, ViewTransform, TransformChanges
    { PROFILE_SCOPE("Transform");         _transformSystem->Update(_registry); }
    // After Transform: WorldTransform of the camera and of the lights. writes: ViewTransform and Projection of the lights
    { PROFILE_SCOPE("Directional Light"); DirectionalLightSystem::Update(_registry); }
    // writes: AspectRatio and Projection of the cameras
    { PROFILE_SCOPE("Projection");        CameraProjectionUpdaterSystem::Update(_registry); }
    // After Transform and Projection: ViewTransform, Projection. writes: ViewFrustum
    { PROFILE_SCOPE("Camera");            CameraSystem::Update(_registry); }
    // After Transform: TransformChanges, WorldTransform, WorldBoundingBox. writes: OctreeLocation, Octree
    { PROFILE_SCOPE("Spatial");           SpatialSystem::Update(_registry); }

    // ---- Phase 3: rendering.
    { PROFILE_SCOPE("GUI Begin"); _guiDrawer->BeginFrame(); }
    // After the whole simulation, and after Pick Request: PickRequest. writes: PickResult
    { PROFILE_SCOPE("Renderer");  _rendererSystem->Update(_registry); }
    // After Renderer: PickResult. writes: SelectedTag
    { PROFILE_SCOPE("Picking");   PickSelectionSystem::Update(_registry); }

    // ---- Phase 4: editor.
    // After Renderer: it displays the framebuffers. It may edit any component; entities are only marked with DeadTag.
    { PROFILE_SCOPE("GUI Draw");   _guiDrawer->DrawUI(_registry, _dispatcher); }
    { PROFILE_SCOPE("GUI Render"); _guiDrawer->Render(); }

    // ---- Phase 5: cleanup.
    { PROFILE_SCOPE("Cleanup"); DestroyEventsSystem::Update(_registry); DestroyDeadSystem::Update(_registry); }

    { PROFILE_SCOPE("SwapBuffers"); _window->Update(); }
}

void Game::_onMousePressed(const WindowsEvents::MousePressedEvent& mousePressedEvent) {
    _registry.emplace<WindowsEvents::MousePressedEvent>(_registry.create(), mousePressedEvent);
}

void Game::_onImportModelRequested(const EditorEvents::ImportModelRequestedEvent& importModelRequestedEvent) {
    // New entities are picked up by the systems: TransformSystem (dirty flag) and SpatialSystem (new bounding boxes).
    ModelLoader modelLoader{_registry, _meshController.get(), _materialController.get()};
    if (modelLoader.ImportModel(importModelRequestedEvent.ModelPath)) {
        Log::Info("Added {} to the scene", Paths::ToUtf8(importModelRequestedEvent.ModelPath.filename()));
    }
}

void Game::_addLight() {
    const auto pointLightEntity{_registry.create()};
    _registry.emplace<Name>(pointLightEntity, "Point Light");
    LightFactory::AddPointLight(_registry, pointLightEntity);
    _registry.get<PointLight>(pointLightEntity).Ambient = glm::vec3{0.2f};
    _registry.get<RelativeTransform>(pointLightEntity).Value.Position = {0.f, 6.f, 0.f};

    const auto dirLightEntity{_registry.create()};
    _registry.emplace<Name>(dirLightEntity, "Directional Light");
    LightFactory::AddDirectionalLight(_registry, dirLightEntity);
    auto& dirLight{_registry.get<DirectionalLight>(dirLightEntity)};
    dirLight.Ambient = {.6f, .6f, .6f};
    dirLight.Diffuse = {0.5, 0.5, 0.5};
    dirLight.Specular = {1.f, 1.f, 1.f};

    const auto shadowRenderTargetEntity{_registry.create()};
    auto& shadowRenderTarget{_registry.emplace<RenderTarget>(shadowRenderTargetEntity)};
    shadowRenderTarget.Viewpoint = dirLightEntity;
    shadowRenderTarget.FramebufferHandle = FramebufferID::Shadow;

    LayersMask shadowRenderLayers{};
    shadowRenderLayers.Layers.set(static_cast<size_t>(RenderLayer::ShadowCasters));
    const RenderPass shadowPass{.ShaderHandle = ShaderID::Shadow, .LayersMask = shadowRenderLayers};
    shadowRenderTarget.Passes.push_back(shadowPass);
}
