#include "Engine.h"

#include "Components/Lights/DirectionalLight.h"
#include "Components/Lights/PointLight.h"
#include "Components/Name.h"
#include "LightFactory.h"
#include "Log.h"
#include "ModelLoader.h"
#include "Platform/Framebuffer.h"
#include "Platform/Paths.h"
#include "Platform/Time.h"
#include "RegistryBindings.h"
#include "RenderTargetFactory.h"
#include "Resources/FrameTime.h"
#include "Resources/InputState.h"
#include "Resources/TransformChanges.h"
#include "Resources/ViewportSizes.h"
#include "ScopedTimer.h"
#include "Systems/CameraProjectionUpdaterSystem.h"
#include "Systems/CameraSystem.h"
#include "Systems/DestroyDeadSystem.h"
#include "Systems/DestroyEventsSystem.h"
#include "Systems/DirectionalLightSystem.h"
#include "Systems/SpatialSystem.h"
#include "TransformUtils.h"

Engine::Engine() {
    _initWindow();
    _initResources();
    _initRenderer();
    _transformSystem = std::make_unique<TransformSystem>(&_threadPool);
}

void Engine::_initWindow() {
    _window = std::make_unique<Window>(_dispatcher);
    _window->Initialize();
    _inputManager = std::make_unique<InputManager>(_window->GetGLFWWindow());
    _dispatcher.sink<WindowsEvents::MousePressedEvent>().connect<&Engine::_onMousePressed>(this);
}

void Engine::_initResources() {
    auto& context{_registry.ctx()};
    context.emplace<FrameTime>();
    context.emplace<InputState>();
    context.emplace<ViewportSizes>();
    context.emplace<TransformChanges>();
    RegistryBindings::ConnectOctree(_registry);
}

void Engine::_initRenderer() {
    const std::string shadersBasePath{Paths::GetShadersDirectory().string() + "/"};

    _framebuffersController = std::make_unique<FramebuffersController>();

    AddViewportFramebuffer(FramebufferID::Main);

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

void Engine::AddViewportFramebuffer(const FramebufferID framebufferID) {
    FramebufferSpec spec{};
    spec.Width = _window->GetWidth();
    spec.Height = _window->GetHeight();
    spec.ColorAttachments.push_back(AttachmentSpec{
        .Format = AttachmentFormat::RGB8,
        .Storage = AttachmentStorage::Texture});
    spec.DepthAttachment = AttachmentSpec{
        .Format = AttachmentFormat::Depth24Stencil8,
        .Storage = AttachmentStorage::Renderbuffer};
    _framebuffersController->AddFramebuffer(framebufferID, std::make_unique<Framebuffer>(std::move(spec)));
}

void Engine::LoadScene(const std::filesystem::path& modelPath) {
    const std::filesystem::path defaultScenePath{Paths::GetAssetsDirectory() / "Default" / "DefaultScene.gltf"};

    bool isSceneLoaded{false};
    if (!modelPath.empty()) {
        isSceneLoaded = ImportModel(modelPath);
        if (!isSceneLoaded) {
            Log::Warning("Falling back to the default scene: {}", Paths::ToUtf8(defaultScenePath));
        }
    }
    if (!isSceneLoaded && !ImportModel(defaultScenePath)) {
        Log::Error("Could not load the default scene, starting with an empty scene.");
    }
    _transformSystem->Init(_registry);
    SpatialSystem::Init(_registry);
    _addDefaultLights();
}

bool Engine::ImportModel(const std::filesystem::path& modelPath) {
    // New entities are picked up by the systems: TransformSystem (dirty flag) and SpatialSystem (new bounding boxes).
    ModelLoader modelLoader{_registry, _meshController.get(), _materialController.get()};
    return modelLoader.ImportModel(modelPath);
}

void Engine::Run(const std::function<void()>& frame) {
    const auto renderFrame{[this, &frame] {
        if (_isRenderingFrame || _window->IsMinimized()) {
            return;
        }
        _isRenderingFrame = true;
        frame();
        _isRenderingFrame = false;
    }};

    // Keep drawing while the window is being resized (the event loop is blocked meanwhile on some platforms).
    _window->SetRefreshCallback(renderFrame);

    while (!_window->ShouldWindowClose()) {
        glfwPollEvents();

        // Nothing is visible while minimized: sleep until something happens instead of spinning.
        if (_window->IsMinimized()) {
            glfwWaitEvents();
            continue;
        }

        renderFrame();
    }

    _window->SetRefreshCallback({});
}

void Engine::BeginFrame() {
    _dispatcher.update();
    Time::UpdateDeltaTime();
    _registry.ctx().get<FrameTime>().DeltaSeconds = Time::GetDeltaTime();
    _registry.ctx().get<InputState>() = _inputManager->Update();
}

void Engine::Simulate() {
    // writes: WorldTransform, ViewTransform, TransformChanges
    { PROFILE_SCOPE("Transform");         _transformSystem->Update(_registry); }
    // After Transform: WorldTransform of the camera and of the lights. writes: ViewTransform and Projection of the lights
    { PROFILE_SCOPE("Directional Light"); DirectionalLightSystem::Update(_registry); }
    // writes: AspectRatio and Projection of the cameras
    { PROFILE_SCOPE("Projection");        CameraProjectionUpdaterSystem::Update(_registry); }
    // After Transform and Projection: ViewTransform, Projection. writes: ViewFrustum
    { PROFILE_SCOPE("Camera");            CameraSystem::Update(_registry); }
    // After Transform: TransformChanges, WorldTransform, WorldBoundingBox. writes: OctreeLocation, Octree
    { PROFILE_SCOPE("Spatial");           SpatialSystem::Update(_registry); }
}

void Engine::Render() {
    // writes: PickResult
    { PROFILE_SCOPE("Renderer"); _rendererSystem->Update(_registry); }
}

void Engine::EndFrame() {
    // The dead entities last: the events may refer to them.
    { PROFILE_SCOPE("Cleanup"); DestroyEventsSystem::Update(_registry); DestroyDeadSystem::Update(_registry); }
    { PROFILE_SCOPE("SwapBuffers"); _window->Update(); }
}

void Engine::_onMousePressed(const WindowsEvents::MousePressedEvent& mousePressedEvent) {
    _registry.emplace<WindowsEvents::MousePressedEvent>(_registry.create(), mousePressedEvent);
}

void Engine::_addDefaultLights() {
    const auto pointLightEntity{_registry.create()};
    _registry.emplace<Name>(pointLightEntity, "Point Light");
    LightFactory::AddPointLight(_registry, pointLightEntity);
    _registry.get<PointLight>(pointLightEntity).Ambient = glm::vec3{0.2f};
    TransformUtils::SetRelativeTransform(_registry, pointLightEntity, Transform{{0.f, 6.f, 0.f}});

    const auto dirLightEntity{_registry.create()};
    _registry.emplace<Name>(dirLightEntity, "Directional Light");
    LightFactory::AddDirectionalLight(_registry, dirLightEntity);
    auto& dirLight{_registry.get<DirectionalLight>(dirLightEntity)};
    dirLight.Ambient = {.6f, .6f, .6f};
    dirLight.Diffuse = {0.5, 0.5, 0.5};
    dirLight.Specular = {1.f, 1.f, 1.f};

    RenderTargetFactory::CreateShadowMap(_registry, dirLightEntity);
}
