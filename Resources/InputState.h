#pragma once

#include "Events/WindowEvents.h"

#include <GLFW/glfw3.h>
#include <glm/vec2.hpp>

#include <bitset>
#include <cstddef>
#include <vector>

// Snapshot of the keyboard and of the mouse, taken by Engine at the beginning of every frame: what happened in the previous frames is
// not in it.
struct InputState {
    // Indexed by GLFW_KEY_* and GLFW_MOUSE_BUTTON_*.
    std::bitset<GLFW_KEY_LAST + 1> Keys{};
    std::bitset<GLFW_MOUSE_BUTTON_LAST + 1> MouseButtons{};

    // Since the previous frame.
    glm::vec2 MouseDelta{};
    float ScrollDelta{};

    // The presses and the releases of the mouse buttons since the previous frame, in order.
    std::vector<WindowsEvents::MousePressedEvent> MouseButtonEvents{};

    [[nodiscard]] bool IsKeyPressed(const int key) const { return Keys[static_cast<std::size_t>(key)]; }

    [[nodiscard]] bool IsMouseButtonPressed(const int button) const { return MouseButtons[static_cast<std::size_t>(button)]; }
};
