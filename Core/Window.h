#pragma once

#include "Events/ApplicationEvents.h"
#include "Events/WindowEvents.h"
#include "GLFW/glfw3.h"

#include <entt/entt.hpp>

#include <cstdint>
#include <functional>
#include <string>

class Window {
public:
    // Opens the window and makes its OpenGL context current: throws if it cannot. A size of 0 picks a size proportional to the
    // primary monitor's work area, and centers the window.
    explicit Window(entt::dispatcher& eventDispatcher, int width = 0, int height = 0, const std::string& windowName = "Vishengine");

    ~Window();

    Window(const Window&) = delete;

    Window& operator=(const Window&) = delete;

    Window(Window&&) = delete;

    Window& operator=(Window&&) = delete;

#pragma region Queries

    [[nodiscard]] bool ShouldWindowClose() const;

    // True while the window is minimized: there is nothing to draw.
    [[nodiscard]] bool IsMinimized() const;

#pragma endregion

    void Update() const;

#pragma region Setters

    // Whether Update() waits for the display, see DisplaySettings. It does when the window is made.
    void SetVSync(bool isOn);

    void SetWidth(int32_t width);

    void SetHeight(int32_t height);

    // Called when the window contents must be redrawn outside of the main loop, e.g. while the user drags the window
    // border on Windows (the event loop is blocked during the resize, so without this the content would freeze).
    void SetRefreshCallback(std::move_only_function<void()> refreshCallback);

#pragma endregion

#pragma region Getters

    [[nodiscard]] int32_t GetWidth() const;

    [[nodiscard]] int32_t GetHeight() const;

    [[nodiscard]] GLFWwindow* GetGLFWWindow() const;

#pragma endregion

private:
    void _setFramebufferSizeCallback() const;

    void _setMouseButtonCallback() const;

    void _setScrollCallback() const;

    void _onExitRequested(ApplicationEvents::ExitRequestedEvent) const;

    GLFWwindow* _window{};

    entt::dispatcher& _eventDispatcher;

    std::move_only_function<void()> _refreshCallback{};

    int32_t _width{};

    int32_t _height{};

    bool _isVSyncOn{true};
};
