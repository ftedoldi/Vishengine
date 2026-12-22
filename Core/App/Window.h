#pragma once

#include "Events/ApplicationEvents.h"
#include "Events/WindowEvents.h"
#include "GLFW/glfw3.h"

#include <entt/entt.hpp>

#include <cstdint>
#include <functional>
#include <string>

/**
 * \brief The window of the application. It sends what the user does with the mouse to the dispatcher, and closes when
 *  an ExitRequestedEvent is delivered.
 */
class Window {
public:
    /**
     * \brief Opens the window in the middle of the screen. It throws if it cannot.
     * \param eventDispatcher Gets the events of the window. It outlives the window.
     * \param width The width of the window, in window coordinates. With 0 the window takes most of the screen.
     * \param height The height of the window, in window coordinates. With 0 the window takes most of the screen.
     * \param windowName The title of the window.
     */
    explicit Window(entt::dispatcher& eventDispatcher, int width = 0, int height = 0, const std::string& windowName = "Vishengine");

    ~Window();

    Window(const Window&) = delete;

    Window& operator=(const Window&) = delete;

    Window(Window&&) = delete;

    Window& operator=(Window&&) = delete;

#pragma region Queries

    /**
     * \brief Tells whether the window was asked to close, by the user or by the application.
     * \return Whether the application has to end.
     */
    [[nodiscard]] bool ShouldWindowClose() const;

    /**
     * \brief Tells whether there is nothing to draw on.
     * \return Whether the window is minimized or has no size.
     */
    [[nodiscard]] bool IsMinimized() const;

#pragma endregion

#pragma region Setters

    /**
     * \brief Changes the width that GetWidth() tells. The window stays as it is.
     * \param width The width, in pixels.
     */
    void SetWidth(int32_t width);

    /**
     * \brief Changes the height that GetHeight() tells. The window stays as it is.
     * \param height The height, in pixels.
     */
    void SetHeight(int32_t height);

    /**
     * \brief Sets what draws the window while the main loop is stopped, e.g. when the user drags its border on
     *  Windows. Without it the window freezes there.
     * \param refreshCallback Draws the window. An empty one draws nothing.
     */
    void SetRefreshCallback(std::move_only_function<void()> refreshCallback);

#pragma endregion

#pragma region Getters

    /**
     * \brief Tells how wide the image of the window is.
     * \return The width, in pixels.
     */
    [[nodiscard]] int32_t GetWidth() const;

    /**
     * \brief Tells how high the image of the window is.
     * \return The height, in pixels.
     */
    [[nodiscard]] int32_t GetHeight() const;

    /**
     * \brief Gives the window as GLFW has it.
     * \return The window, valid as long as this object.
     */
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
};
