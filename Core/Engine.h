#pragma once

#include "AssetStores/AssetLibrary.h"
#include "Events/WindowEvents.h"
#include "InputManager.h"
#include "RenderPipeline.h"
#include "RenderingComponents/FramebufferStore.h"
#include "RenderingComponents/RenderShaders.h"
#include "Systems/TransformSystem.h"
#include "ThreadPool.h"
#include "Window.h"

#include <entt/entt.hpp>

#include <filesystem>
#include <functional>
#include <memory>

// What every application has: the window, the scene, the renderer and the phases of a frame. It knows nothing about the editor.
// The application (Game, EditorApplication) puts the phases in order, along with its own systems, and runs them with Run().
class Engine {
public:
    Engine();

    Engine(const Engine&) = delete;
    Engine& operator=(const Engine&) = delete;

    // Calls frame until the window is closed; also while the window is being resized.
    void Run(const std::function<void()>& frame);

    // Loads the model at modelPath, falling back to the bundled default scene when it is empty or fails to load, and adds the
    // default lights.
    void LoadScene(const std::filesystem::path& modelPath);

    // Adds a model to the scene. Only between two frames.
    bool ImportModel(const std::filesystem::path& modelPath);

    // Adds a framebuffer with the size of the window, and a color texture.
    Handle<Framebuffer> AddViewportFramebuffer();

    // ---- The phases of a frame. Each lists its systems in order, and why.

    // What happened outside of the systems since the last frame becomes data: events, time, input. It may create entities.
    void BeginFrame();

    void Simulate();

    void Render();

    // Discards the events, destroys the dead entities and shows the frame.
    void EndFrame();

    // ----

    [[nodiscard]] entt::registry& GetRegistry() { return _registry; }

    // For what is outside of the systems, e.g. the window and the editor.
    [[nodiscard]] entt::dispatcher& GetDispatcher() const { return _dispatcher; }

    [[nodiscard]] const Window& GetWindow() const { return *_window; }

    [[nodiscard]] const FramebufferStore& GetFramebuffers() const { return _framebuffers; }

    // Where the application draws its main view.
    [[nodiscard]] Handle<Framebuffer> GetMainFramebuffer() const { return _mainFramebuffer; }

private:
    void _initWindow();

    // Creates the singletons of the scene, in the registry context, and the registry bindings.
    void _initResources();

    void _initRenderer();

    void _addDefaultLights();

    void _onMousePressed(const WindowsEvents::MousePressedEvent& mousePressedEvent);

    // Declared first so they are destroyed last: everything below refers to the registry and the dispatcher,
    // and releases GL resources that need the window's GL context.
    entt::registry _registry{};

    // In the registry context, as the other resources.
    entt::dispatcher& _dispatcher{_registry.ctx().emplace<entt::dispatcher>()};

    std::unique_ptr<Window> _window{};

    // Prevents re-entrant frames (the window refresh callback can fire while events are being polled).
    bool _isRenderingFrame{false};

    ThreadPool _threadPool{};

    std::unique_ptr<AssetLibrary> _assets{};

    std::unique_ptr<RenderShaders> _shaders{};

    FramebufferStore _framebuffers{};

    Handle<Framebuffer> _mainFramebuffer{};

    Handle<Framebuffer> _shadowMap{};

    std::unique_ptr<RenderPipeline> _renderPipeline{};

    std::unique_ptr<InputManager> _inputManager{};

    std::unique_ptr<TransformSystem> _transformSystem{};
};
