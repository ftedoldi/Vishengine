#include "Engine.h"

#include "Components/Lights/DirectionalLight.h"
#include "Components/Lights/PointLight.h"
#include "Components/Name.h"
#include "Core/Reflection/EngineReflection.h"
#include "Core/Factories/LightFactory.h"
#include "Core/Log.h"
#include "Core/ModelLoader.h"
#include "Platform/Framebuffer.h"
#include "Platform/Paths.h"
#include "Core/Factories/RenderTargetFactory.h"
#include "Debug/Draw/DebugLines.h"
#include "Debug/Draw/DebugShowFlags.h"
#include "Debug/Draw/ParticleLines.h"
#include "Resources/ClothShapes.h"
#include "Resources/PhysicsState.h"
#include "Resources/DisplaySettings.h"
#include "Resources/FrameTime.h"
#include "Resources/InputState.h"
#include "Resources/MeshPicking.h"
#include "Resources/PhysicsSettings.h"
#include "Resources/SimulationSettings.h"
#include "Resources/TransformChanges.h"
#include "Resources/ViewportSizes.h"
#include "ScopedTimer.h"
#include "Systems/CameraProjectionSystem.h"
#include "Systems/DestroyDeadSystem.h"
#include "Systems/DirectionalLightSystem.h"
#include "Core/TransformUtils.h"

#include <memory>
#include <utility>

Engine::Engine()
    : _window{_dispatcher},
      _assets{_registry},
      _shaders{Paths::GetShadersDirectory()},
      _mainFramebuffer{AddViewportFramebuffer()},
      _renderPipeline{_registry, _assets, _shaders, _framebuffers},
      _inputManager{_window.GetGLFWWindow()},
      _transformSystem{&_threadPool},
      _gpuParticleSolver{Paths::GetShadersDirectory()},
      _physicsSystem{_registry, &_gpuParticleSolver, &_assets.Meshes},
      _clothMeshSystem{_assets.Meshes, _assets.Materials, Paths::GetShadersDirectory()} {
    VE::Reflection::RegisterEngineComponents();
    _dispatcher.sink<WindowsEvents::MousePressedEvent>().connect<&Engine::_onMousePressed>(this);
    _dispatcher.sink<WindowsEvents::MouseScrolledEvent>().connect<&Engine::_onMouseScrolled>(this);
    _initResources();
}

void Engine::Run(std::move_only_function<void()> frame) {
    const auto renderFrame{[this, &frame] {
        if (_isRenderingFrame || _window.IsMinimized()) {
            return;
        }
        _isRenderingFrame = true;
        frame();
        _isRenderingFrame = false;
    }};

    // Keep drawing while the window is being resized (the event loop is blocked meanwhile on some platforms).
    _window.SetRefreshCallback(renderFrame);

    while (!_window.ShouldWindowClose()) {
        glfwPollEvents();

        // Nothing is visible while minimized: sleep until something happens instead of spinning.
        if (_window.IsMinimized()) {
            glfwWaitEvents();
            continue;
        }

        renderFrame();
    }

    _window.SetRefreshCallback({});
}

#pragma region Scene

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
    _transformSystem.Init(_registry);
    _addDefaultLights();
}

bool Engine::ImportModel(const std::filesystem::path& modelPath) {
    // New entities are picked up by the systems: TransformSystem (dirty flag), and in the editor SpatialSystem (new bounding boxes).
    ModelLoader modelLoader{_registry, _assets};
    return modelLoader.ImportModel(modelPath);
}

Handle<Framebuffer> Engine::AddViewportFramebuffer() {
    FramebufferSpec spec{};
    spec.Width = _window.GetWidth();
    spec.Height = _window.GetHeight();
    spec.ColorAttachments.push_back(AttachmentSpec{
        .Format = AttachmentFormat::RGB8,
        .Storage = AttachmentStorage::Texture});
    spec.DepthAttachment = AttachmentSpec{
        .Format = AttachmentFormat::Depth24Stencil8,
        .Storage = AttachmentStorage::Renderbuffer};
    return _framebuffers.Add(std::make_unique<Framebuffer>(std::move(spec)));
}

#pragma endregion

#pragma region Frame phases

void Engine::BeginFrame() {
    // Before the events: the ones of the mouse buttons and of the wheel are added to it.
    _registry.ctx().get<InputState>() = _inputManager.Update();
    _dispatcher.update();
    auto& context{_registry.ctx()};
    context.get<FrameTime>() = _clock.Tick(glfwGetTime(), context.get<SimulationSettings>());
}

void Engine::Simulate() {
    // First: the simulated objects move, then the transforms follow them. reads: FrameTime, PhysicsSettings.
    // writes: ParticleBody, ClothShapes, PhysicsState
    { PROFILE_SCOPE("Physics");           _physicsSystem.Update(_registry); }
    // After Physics: where the particles of the cloths are. Before Transform: a mesh made now is placed with its node in this frame.
    // reads: ClothShapes. writes: ClothMesh, the mesh nodes of the cloths, BoundingBox
    { PROFILE_SCOPE("Cloth meshes");      _clothMeshSystem.Update(_registry); }
    // writes: WorldTransform, ViewTransform, TransformChanges
    { PROFILE_SCOPE("Transform");         _transformSystem.Update(_registry); }
    // After Transform: WorldTransform of the camera and of the lights. writes: ViewTransform and Projection of the lights
    { PROFILE_SCOPE("Directional Light"); DirectionalLightSystem::Update(_registry); }
    // writes: Projection of the cameras
    { PROFILE_SCOPE("Projection");        CameraProjectionSystem::Update(_registry); }
}

void Engine::Render() {
    { PROFILE_SCOPE("Renderer"); _renderPipeline.Update(_registry); }
}

void Engine::EndFrame() {
    // After every system: none of them has an entity disappear while it uses it.
    { PROFILE_SCOPE("Cleanup"); DestroyDeadSystem::Update(_registry); }
    // reads: DisplaySettings
    _window.SetVSync(_registry.ctx().get<DisplaySettings>().VSync);
    { PROFILE_SCOPE("SwapBuffers"); _window.Update(); }
}

#pragma endregion

#pragma region Getters

entt::registry& Engine::GetRegistry() {
    return _registry;
}

AssetLibrary& Engine::GetAssets() {
    return _assets;
}

ThreadPool& Engine::GetThreadPool() {
    return _threadPool;
}

entt::dispatcher& Engine::GetDispatcher() const {
    return _dispatcher;
}

const Window& Engine::GetWindow() const {
    return _window;
}

const FramebufferStore& Engine::GetFramebuffers() const {
    return _framebuffers;
}

Handle<Framebuffer> Engine::GetMainFramebuffer() const {
    return _mainFramebuffer;
}

#pragma endregion

void Engine::_initResources() {
    auto& context{_registry.ctx()};
    context.emplace<FrameTime>();
    context.emplace<SimulationSettings>();
    context.emplace<PhysicsSettings>();
    context.emplace<DisplaySettings>();
    context.emplace<InputState>();
    context.emplace<ViewportSizes>();
    context.emplace<TransformChanges>();
    context.emplace<DebugShowFlags>();
    context.emplace<DebugLines>();
    context.emplace<ParticleLines>();
    context.emplace<ClothShapes>();
    context.emplace<PhysicsState>();
    context.emplace<MeshPicking>();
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
    const auto shadowMap{_framebuffers.Add(std::make_unique<Framebuffer>(std::move(shadowSpec)))};
    RenderTargetFactory::CreateShadowMap(_registry, dirLightEntity, shadowMap);
}

void Engine::_onMousePressed(const WindowsEvents::MousePressedEvent& mousePressedEvent) {
    _registry.ctx().get<InputState>().MouseButtonEvents.push_back(mousePressedEvent);
}

void Engine::_onMouseScrolled(const WindowsEvents::MouseScrolledEvent& mouseScrolledEvent) {
    _registry.ctx().get<InputState>().ScrollDelta += mouseScrolledEvent.YOffset;
}
