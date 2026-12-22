#pragma once

/**
 * \brief What the user does with the mouse on the window. The events are sent with enqueue() of the dispatcher,
 *  always, and delivered at the beginning of the next frame.
 */
namespace WindowsEvents {

/**
 * \brief A mouse button was pressed or released. The systems find it in InputState.
 */
struct MousePressedEvent {
    /**
     * \brief The button, one of GLFW_MOUSE_BUTTON_*.
     */
    int Button{};

    /**
     * \brief What happened to it, GLFW_PRESS or GLFW_RELEASE.
     */
    int Action{};

    /**
     * \brief How far the mouse was from the left of the window, in window coordinates.
     */
    float XMousePosition{};

    /**
     * \brief How far the mouse was from the top of the window, in window coordinates.
     */
    float YMousePosition{};
};

/**
 * \brief The mouse wheel was turned. The systems find the sum of these events in InputState.
 */
struct MouseScrolledEvent {
    /**
     * \brief How much the wheel was turned, positive away from the user.
     */
    float YOffset{};
};

}
