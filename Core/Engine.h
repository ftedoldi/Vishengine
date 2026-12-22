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
#include "Systems/ClothMeshSystem.h"
#include "Systems/PhysicsSystem.h"
#include "Systems/TransformSystem.h"
#include "ThreadPool.h"
#include "Window.h"

#include <entt/entt.hpp>

#include <filesystem>
#include <functional>

/// @brief What every application has: the window, the scene, the renderer and the phases of a frame. The application puts the phases in
/// order, with its own systems between them, and runs them with Run().
class Engine {
public:
    Engine();

    Engine(const Engine&) = delete("its members refer to each other");

    Engine& operator=(const Engine&) = delete("its members refer to each other");

    /// @brief Calls frame until the window is closed, also while the window is being resized.
    void Run(std::move_only_function<void()> frame);

#pragma region Scene

    /// @brief Loads a model, or the default scene when the path is empty or the model cannot be loaded, and adds the default lights.
    void LoadScene(const std::filesystem::path& modelPath);

    /// @brief Adds a model to the scene. Only between two frames.
    /// @return Whether it could be loaded.
    bool ImportModel(const std::filesystem::path& modelPath);

    /// @brief Adds a framebuffer to draw a view on, as large as the window.
    Handle<Framebuffer> AddViewportFramebuffer();

#pragma endregion

#pragma region Frame phases

    /// @brief What happened outside of the systems since the last frame becomes data: events, input, and the time (FrameTime).
    void BeginFrame();

    void Simulate();

    void Render();

    /// @brief Destroys the dead entities and shows the frame.
    void EndFrame();

#pragma endregion

#pragma region Getters

    [[nodiscard]] entt::registry& GetRegistry();

    /// @brief What the scene is drawn with, e.g. to make objects from code with MeshShapes and MeshNodeFactory.
    [[nodiscard]] AssetLibrary& GetAssets();

    /// @brief For the systems of the application that split their work among threads.
    [[nodiscard]] ThreadPool& GetThreadPool();

    /// @brief For what is outside of the systems, e.g. the window and the editor.
    [[nodiscard]] entt::dispatcher& GetDispatcher() const;

    [[nodiscard]] const Window& GetWindow() const;

    [[nodiscard]] GpuDevice& GetDevice();

    /// @brief The images of the window that the frame is shown on.
    [[nodiscard]] GpuSwapchain& GetSwapchain();

    [[nodiscard]] const FramebufferStore& GetFramebuffers() const;

    /// @brief Where the application draws its main view.
    [[nodiscard]] Handle<Framebuffer> GetMainFramebuffer() const;

#pragma endregion

private:
    // Creates the singletons of the scene, in the registry context, and the registry bindings.
    void _initResources();

    void _addDefaultLights();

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

    RenderPipeline _renderPipeline;

    InputManager _inputManager;

    TransformSystem _transformSystem;

    // Before the system that adds to it.
    GpuParticleSolver _gpuParticleSolver;

    PhysicsSystem _physicsSystem;

    ClothMeshSystem _clothMeshSystem;
};
