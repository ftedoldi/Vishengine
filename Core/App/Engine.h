#pragma once

#include "AssetStores/AssetLibrary.h"
#include "AssetStores/Handle.h"
#include "Events/WindowEvents.h"
#include "FrameClock.h"
#include "InputManager.h"
#include "Physics/Gpu/GpuParticleSolver.h"
#include "Platform/Gpu/Framebuffer.h"
#include "Platform/Gpu/GpuDevice.h"
#include "Platform/Gpu/GpuSwapchain.h"
#include "Platform/Gpu/VulkanInstance.h"
#include "RenderPipeline.h"
#include "RenderingComponents/FramebufferStore.h"
#include "RenderingComponents/RenderShaders.h"
#include "Shaders/GlslShaders/Common/SceneConstants.h"
#include "Systems/LooseParticleSystem.h"
#include "Systems/ParticleMeshSystem.h"
#include "Systems/PhysicsEffectsSystem.h"
#include "Systems/PhysicsSystem.h"
#include "Systems/TransformSystem.h"
#include "Threading/ThreadPool.h"
#include "Window.h"

#include <entt/entt.hpp>

#include <array>
#include <filesystem>
#include <functional>
#include <span>
#include <string>
#include <vector>

/**
 * \brief What every application has: the window, the scene, the renderer and the phases of a frame. The application
 *  puts the phases in order, with its own systems between them.
 */
class Engine {
public:
    Engine();

    Engine(const Engine&) = delete("its members refer to each other");

    Engine& operator=(const Engine&) = delete("its members refer to each other");

    /**
     * \brief Calls a function for every frame until the window is closed, also while the window is being resized. Not
     *  while it is minimized.
     * \param frame Makes a frame: it calls the phases, from BeginFrame() to EndFrame().
     */
    void Run(std::move_only_function<void()> frame);

#pragma region Scene

    /**
     * \brief Loads the first scene: a scene file, or a model with the default lights. When it cannot be loaded, the
     *  default scene takes its place: the model Default/DefaultScene.gltf of the assets, or nothing if there is none.
     * \param path The file of the scene or of the model, empty for the default scene.
     * \return False when the file could not be loaded.
     */
    bool LoadScene(const std::filesystem::path& path);

    /**
     * \brief Opens a scene file in place of the scene, which stays when the file cannot be read. Only between two
     *  frames, or when an event is delivered.
     * \param scenePath The file of the scene. The cameras of the old scene go with it.
     * \return Whether it could be opened. If not, the reason is in the log.
     */
    bool OpenScene(const std::filesystem::path& scenePath);

    /**
     * \brief Saves the scene in a file. What has a NotSavedTag, and the state of the simulation, are not in it.
     * \param scenePath The file, which can be there already.
     * \return Whether it could be saved. If not, the reason is in the log.
     */
    bool SaveScene(const std::filesystem::path& scenePath) const;

    /**
     * \brief Puts a copy of the scene in place of the scene. Only between two frames, or when an event is delivered.
     * \param copy The copy, as VE::Serialization::WriteScene() wrote it.
     * \return The entities of the scene, in the order of the copy. None when it is not a scene: the reason is in the log.
     */
    std::vector<entt::entity> RestoreScene(std::string copy);

    /**
     * \brief Adds a model to the scene. Only between two frames, or when an event is delivered.
     * \param modelPath The file of the model.
     * \return Whether it could be loaded. If not, the reason is in the log.
     */
    bool ImportModel(const std::filesystem::path& modelPath);

    /**
     * \brief Adds a framebuffer to draw a view on, as large as the window is now.
     * \return The framebuffer, which lives as long as the engine.
     */
    Handle<Framebuffer> AddViewportFramebuffer();

#pragma endregion

#pragma region Frame phases

    /**
     * \brief Begins a frame: what happened outside of the systems since the last one becomes data. The events are
     *  delivered, the input and the time (FrameTime) are up to date. It may wait for the GPU.
     */
    void BeginFrame();

    /**
     * \brief Runs the simulation for the time of the frame. The transforms in the world, the lights and the
     *  projections follow.
     */
    void Simulate();

    /**
     * \brief Draws the views of the scene on their framebuffers. After Simulate().
     */
    void Render();

    /**
     * \brief Ends a frame: destroys the dead entities and shows the image of the window.
     */
    void EndFrame();

#pragma endregion

#pragma region Getters

    /**
     * \brief Gives the registry of the scene.
     * \return The registry, which lives as long as the engine.
     */
    [[nodiscard]] entt::registry& GetRegistry();

    /**
     * \brief Gives what the scene is drawn with, e.g. to make objects from code with MeshShapes and MeshNodeFactory.
     * \return The meshes, the materials and the textures.
     */
    [[nodiscard]] AssetLibrary& GetAssets();

    /**
     * \brief Gives the threads of the engine, for the systems of the application that split their work.
     * \return The threads.
     */
    [[nodiscard]] ThreadPool& GetThreadPool();

    /**
     * \brief Gives the dispatcher of the events, for what is outside of the systems, e.g. the window and the editor.
     * \return The dispatcher.
     */
    [[nodiscard]] entt::dispatcher& GetDispatcher() const;

    /**
     * \brief Gives the window of the application.
     * \return The window.
     */
    [[nodiscard]] const Window& GetWindow() const;

    /**
     * \brief Gives the GPU device that everything is drawn with.
     * \return The GPU device.
     */
    [[nodiscard]] GpuDevice& GetDevice();

    /**
     * \brief Gives the images of the window that the frame is shown on.
     * \return The swapchain of the window.
     */
    [[nodiscard]] GpuSwapchain& GetSwapchain();

    /**
     * \brief Gives the framebuffers that the scene is drawn on.
     * \return The framebuffers.
     */
    [[nodiscard]] const FramebufferStore& GetFramebuffers() const;

    /**
     * \brief Tells where the application draws its main view.
     * \return The framebuffer of the main view.
     */
    [[nodiscard]] Handle<Framebuffer> GetMainFramebuffer() const;

#pragma endregion

private:
    // Creates the singletons of the scene, in the registry context, and the registry bindings.
    void _initResources();

    // The model, without the lights.
    void _loadDefaultScene();

    void _addDefaultLights();

    // After the entities of another scene were added: destroys the old ones, and makes what a scene does not have in itself.
    void _finishScene(std::span<const entt::entity> oldEntities);

    // Keeps the shadow maps with a directional light of the scene: the first one, until it goes, and then another.
    void _updateShadowMaps();

    void _onMousePressed(const WindowsEvents::MousePressedEvent& mousePressedEvent);

    void _onMouseScrolled(const WindowsEvents::MouseScrolledEvent& mouseScrolledEvent);

    // Declared first so they are destroyed last: everything below refers to the registry and the dispatcher,
    // and releases resources of the GPU that need the device.
    entt::registry _registry{};

    // In the registry context, as the other resources.
    entt::dispatcher& _dispatcher{_registry.ctx().emplace<entt::dispatcher>()};

    // The members are values: built in this order by the constructor, destroyed in the opposite one. The window and the device come
    // before everything that uses the GPU, the stores before what refers to them.
    Window _window;

    GpuDevice _device{GpuPresentation::Window};

    GpuSwapchain _swapchain;

    // Prevents re-entrant frames (the window refresh callback can fire while events are being polled).
    bool _isRenderingFrame{false};

    ThreadPool _threadPool{};

    FrameClock _clock{};

    AssetLibrary _assets;

    RenderShaders _shaders;

    FramebufferStore _framebuffers{};

    Handle<Framebuffer> _mainFramebuffer;

    // Null until a scene has a directional light.
    std::array<Handle<Framebuffer>, VE::Scene::ShadowCascadeCount> _shadowMaps{};

    RenderPipeline _renderPipeline;

    InputManager _inputManager;

    TransformSystem _transformSystem;

    PhysicsSystem _physicsSystem;

    // Before the system that adds to it.
    GpuParticleSolver _gpuParticleSolver;

    PhysicsEffectsSystem _physicsEffectsSystem;

    ParticleMeshSystem _particleMeshSystem;

    LooseParticleSystem _looseParticleSystem;
};
