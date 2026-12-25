#include "Engine.h"

#include "Components/Lights/DirectionalLight.h"
#include "Components/Lights/PointLight.h"
#include "Components/Lights/ShadowCascade.h"
#include "Components/Name.h"
#include "Components/RenderingComponents.h"
#include "Coordinates/Transform.h"
#include "Core/Reflection/EngineReflection.h"
#include "Core/EntityUtils.h"
#include "Core/Factories/LightFactory.h"
#include "Core/Log.h"
#include "Core/ModelLoader.h"
#include "Core/Serialization/SceneFile.h"
#include "Core/Serialization/SceneReader.h"
#include "Core/Serialization/SceneWriter.h"
#include "Platform/Gpu/Framebuffer.h"
#include "Platform/Paths.h"
#include "Core/Factories/RenderTargetFactory.h"
#include "RenderingComponents/RenderFormats.h"
#include "RenderingComponents/ViewImages.h"
#include "Resources/DrawnParticles.h"
#include "Debug/Draw/DebugLines.h"
#include "Debug/Draw/DebugShowFlags.h"
#include "Resources/DisplaySettings.h"
#include "Resources/FrameTime.h"
#include "Resources/ImageSettings.h"
#include "Resources/InputState.h"
#include "Resources/InstancedMeshes.h"
#include "Resources/MeshPicking.h"
#include "Debug/Draw/ParticleLines.h"
#include "Resources/PhysicsColliders.h"
#include "Resources/PhysicsEffectsState.h"
#include "Resources/PhysicsSettings.h"
#include "Resources/PhysicsState.h"
#include "Resources/SimulationSettings.h"
#include "Resources/TransformChanges.h"
#include "Resources/ViewportSizes.h"
#include "ScopedTimer.h"
#include "Systems/CameraProjectionSystem.h"
#include "Systems/DestroyDeadSystem.h"
#include "Systems/ShadowCascadeSystem.h"
#include "Core/TransformUtils.h"

#include <cstdint>
#include <filesystem>
#include <memory>
#include <system_error>
#include <utility>

Engine::Engine()
    : _window{_dispatcher},
      _swapchain{_device, _window.GetGLFWWindow(), GpuVSync::On},
      _assets{_registry, _device},
      _shaders{_device, Paths::GetSpirvDirectory()},
      _mainFramebuffer{AddViewportFramebuffer()},
      _renderPipeline{_registry, _device, _assets, _shaders, _framebuffers},
      _inputManager{_window.GetGLFWWindow()},
      _transformSystem{&_threadPool},
      _physicsSystem{_registry, &_assets.Meshes, &_threadPool},
      _gpuParticleSolver{_device, Paths::GetSpirvDirectory()},
      _physicsEffectsSystem{_registry, _gpuParticleSolver},
      _particleMeshSystem{_device, _assets.Meshes, _assets.Materials, Paths::GetSpirvDirectory()},
      _looseParticleSystem{_assets.Meshes, _assets.Materials} {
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

bool Engine::LoadScene(const std::filesystem::path& path) {
    const bool isScene{VE::Serialization::IsSceneFile(path)};
    const bool isLoaded{!path.empty() && (isScene ? OpenScene(path) : ImportModel(path))};
    if (!isLoaded) {
        if (!path.empty()) {
            Log::Warning("Falling back to the default scene");
        }
        _loadDefaultScene();
    }
    // A scene file has its own lights, or none.
    if (!isLoaded || !isScene) {
        _addDefaultLights();
    }
    _transformSystem.Init(_registry);
    return isLoaded || path.empty();
}

bool Engine::OpenScene(const std::filesystem::path& scenePath) {
    const auto oldEntities{VE::Serialization::CollectSceneEntities(_registry)};
    if (const auto result{VE::Serialization::LoadScene(_registry, scenePath)}; !result) {
        Log::Error("Could not open the scene '{}': {}", Paths::ToUtf8(scenePath), result.error());
        return false;
    }
    _finishScene(oldEntities);
    return true;
}

std::vector<entt::entity> Engine::RestoreScene(std::string copy) {
    const auto oldEntities{VE::Serialization::CollectSceneEntities(_registry)};
    auto entities{VE::Serialization::ReadScene(_registry, std::move(copy))};
    if (!entities) {
        Log::Error("Could not go back to the copy of the scene: {}", entities.error());
        return {};
    }
    _finishScene(oldEntities);
    return std::move(*entities);
}

bool Engine::SaveScene(const std::filesystem::path& scenePath) const {
    if (const auto result{VE::Serialization::SaveScene(_registry, scenePath)}; !result) {
        Log::Error("Could not save the scene '{}': {}", Paths::ToUtf8(scenePath), result.error());
        return false;
    }
    return true;
}

bool Engine::ImportModel(const std::filesystem::path& modelPath) {
    // New entities are picked up by the systems: TransformSystem (dirty flag), and in the editor SpatialSystem (new bounding boxes).
    ModelLoader modelLoader{_registry, _assets};
    return modelLoader.ImportModel(modelPath);
}

Handle<Framebuffer> Engine::AddViewportFramebuffer() {
    return _framebuffers.Add(std::make_unique<Framebuffer>(_device, VE::ViewImages::MakeSpec({_window.GetWidth(), _window.GetHeight()})));
}

#pragma endregion

#pragma region Frame phases

void Engine::BeginFrame() {
    // The slot of this frame: waits for the frame that used it two before, and frees what that one used.
    _device.BeginFrame();
    // Before the events: the ones of the mouse buttons and of the wheel are added to it.
    _registry.ctx().get<InputState>() = _inputManager.Update();
    _dispatcher.update();
    auto& context{_registry.ctx()};
    context.get<FrameTime>() = _clock.Tick(glfwGetTime(), context.get<SimulationSettings>());
}

void Engine::Simulate() {
    // First: the simulated objects move, then the transforms follow them. reads: FrameTime, PhysicsSettings.
    // writes: ParticleBody, DrawnParticles, PhysicsState, PhysicsColliders
    { PROFILE_SCOPE("Physics");           _physicsSystem.Update(_registry); }
    // After Physics: the colliders that stop the effects. reads: FrameTime, PhysicsSettings, PhysicsColliders.
    // writes: EffectBody, PhysicsEffectsState
    { PROFILE_SCOPE("Physics effects");   _physicsEffectsSystem.Update(_registry); }
    // After the two: where the particles are. Before Transform: a mesh made now is placed with its node in this frame.
    // reads: DrawnParticles, PhysicsEffectsState. writes: ParticleMesh, the mesh nodes of the cloths and of the ropes, BoundingBox
    { PROFILE_SCOPE("Particle meshes");   _particleMeshSystem.Update(_registry); }
    // After the two as well. reads: DrawnParticles, PhysicsEffectsState. writes: InstancedMeshes
    { PROFILE_SCOPE("Loose particles");   _looseParticleSystem.Update(_registry); }
    // writes: WorldTransform, ViewTransform, TransformChanges
    { PROFILE_SCOPE("Transform");         _transformSystem.Update(_registry); }
    // writes: Projection of the cameras
    { PROFILE_SCOPE("Projection");        CameraProjectionSystem::Update(_registry); }
    // Before the system that fits them: the ones of a new light have to be fitted in this frame.
    _updateShadowMaps();
    // After Transform and Projection: where the light and the camera are, and what the camera sees.
    // writes: ViewTransform and Projection of the shadow maps
    { PROFILE_SCOPE("Shadow cascades");   ShadowCascadeSystem::Update(_registry); }
}

void Engine::Render() {
    { PROFILE_SCOPE("Renderer"); _renderPipeline.Update(_registry); }
}

void Engine::EndFrame() {
    // After every system: none of them has an entity disappear while it uses it.
    { PROFILE_SCOPE("Cleanup"); DestroyDeadSystem::Update(_registry); }
    // reads: DisplaySettings
    _swapchain.SetVSync(_registry.ctx().get<DisplaySettings>().VSync ? GpuVSync::On : GpuVSync::Off);
    { PROFILE_SCOPE("Present"); _swapchain.Present(); }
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

GpuDevice& Engine::GetDevice() {
    return _device;
}

GpuSwapchain& Engine::GetSwapchain() {
    return _swapchain;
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
    context.emplace<ImageSettings>();
    context.emplace<DisplaySettings>();
    context.emplace<InputState>();
    context.emplace<ViewportSizes>();
    context.emplace<TransformChanges>();
    context.emplace<DebugLines>();
    context.emplace<ParticleLines>();
    context.emplace<DebugShowFlags>();
    context.emplace<PhysicsState>();
    context.emplace<PhysicsColliders>();
    context.emplace<PhysicsEffectsState>();
    context.emplace<DrawnParticles>();
    context.emplace<InstancedMeshes>();
    context.emplace<MeshPicking>();
}

void Engine::_loadDefaultScene() {
    const auto path{Paths::GetAssetsDirectory() / "Default" / "DefaultScene.gltf"};
    // A game may have none.
    if (std::error_code error{}; !std::filesystem::exists(path, error)) {
        Log::Info("There is no default scene: starting with an empty one");
    } else if (!ImportModel(path)) {
        Log::Error("Could not load the default scene, starting with an empty scene.");
    }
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
}

void Engine::_finishScene(const std::span<const entt::entity> oldEntities) {
    // Only when the new ones are there: what is not a scene leaves the old one. Before the meshes: the memory of the old ones is free again.
    for (const auto entity : oldEntities) {
        EntityUtils::DestroyHierarchy(_registry, entity);
    }
    ModelLoader{_registry, _assets}.AddMissingMeshes();
}

void Engine::_updateShadowMaps() {
    const auto lights{_registry.view<const DirectionalLight>()};
    const auto cascades{_registry.view<const ShadowCascade>()};
    if (!cascades.empty()) {
        // They are all of the same light.
        if (lights.contains(cascades.get<const ShadowCascade>(cascades.front()).Light)) {
            return;
        }
        // Its light was taken away, or went with its scene.
        _registry.destroy(cascades.begin(), cascades.end());
    }
    if (lights.empty()) {
        return;
    }
    for (uint32_t index{0}; index < _shadowMaps.size(); ++index) {
        auto& shadowMap{_shadowMaps[index]};
        if (!shadowMap) {
            constexpr auto size{static_cast<int32_t>(VE::Scene::ShadowMapSize)};
            FramebufferSpec spec{.Width = size, .Height = size, .DepthFormat = VE::RenderFormats::Depth, .ResizableWithViewport = false};
            shadowMap = _framebuffers.Add(std::make_unique<Framebuffer>(_device, std::move(spec)));
        }
        // The first light that was added: a view goes from the last.
        RenderTargetFactory::CreateShadowMap(_registry, {.Light = lights.back(), .Index = index}, shadowMap);
    }
}

void Engine::_onMousePressed(const WindowsEvents::MousePressedEvent& mousePressedEvent) {
    _registry.ctx().get<InputState>().MouseButtonEvents.push_back(mousePressedEvent);
}

void Engine::_onMouseScrolled(const WindowsEvents::MouseScrolledEvent& mouseScrolledEvent) {
    _registry.ctx().get<InputState>().ScrollDelta += mouseScrolledEvent.YOffset;
}
