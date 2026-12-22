#pragma once

#include "Events/WindowEvents.h"

#include <GLFW/glfw3.h>
#include <glm/vec2.hpp>

#include <bitset>
#include <vector>

/**
 * \brief The keyboard and the mouse at the beginning of the frame, and what happened to them since the previous one.
 */
struct InputState {
    /**
     * \brief The keys that are down, by GLFW_KEY_*.
     */
    std::bitset<GLFW_KEY_LAST + 1> Keys{};

    /**
     * \brief The buttons of the mouse that are down, by GLFW_MOUSE_BUTTON_*.
     */
    std::bitset<GLFW_MOUSE_BUTTON_LAST + 1> MouseButtons{};

    /**
     * \brief How far the mouse has moved since the previous frame, in the coordinates of the screen: y grows
     *  downwards.
     */
    glm::vec2 MouseDelta{};

    /**
     * \brief How far the wheel has turned since the previous frame, positive when it is turned away from the user.
     */
    float ScrollDelta{};

    /**
     * \brief The presses and the releases of the mouse buttons since the previous frame, in order.
     */
    std::vector<WindowsEvents::MousePressedEvent> MouseButtonEvents{};

#pragma region Queries

    /**
     * \brief Tells whether a key is down.
     * \param key One of GLFW_KEY_*, but not the unknown one.
     * \return Whether the key was down at the beginning of the frame.
     */
    [[nodiscard]] bool IsKeyPressed(int key) const;

    /**
     * \brief Tells whether a button of the mouse is down.
     * \param button One of GLFW_MOUSE_BUTTON_*.
     * \return Whether the button was down at the beginning of the frame.
     */
    [[nodiscard]] bool IsMouseButtonPressed(int button) const;

#pragma endregion
};
