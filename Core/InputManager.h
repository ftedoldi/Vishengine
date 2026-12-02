#pragma once

#include "Resources/InputState.h"

#include "glm/glm.hpp"

#include <GLFW/glfw3.h>

// Reads the input of a window. The systems only see the InputState it produces once per frame. (The events of the mouse buttons and
// of the wheel come from Window: see Engine.)
class InputManager {
public:
    explicit InputManager(GLFWwindow* window);

    // The current state of the window; the movement of the mouse is the one since the previous call.
    [[nodiscard]] InputState Update();

private:
    GLFWwindow* _mainWindow{};

    glm::dvec2 _lastMousePos{};
};
