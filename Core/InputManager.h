#pragma once

#include "Resources/InputState.h"

#include "glm/glm.hpp"

#include <GLFW/glfw3.h>

// Reads the input of a window. The systems only see the InputState it produces once per frame. (The events of the mouse buttons come
// from Window: see Engine.)
class InputManager {
public:
    explicit InputManager(GLFWwindow* window);

    ~InputManager();

    InputManager(const InputManager&) = delete;
    InputManager& operator=(const InputManager&) = delete;

    // The current state of the window; the movements are the ones since the previous call.
    [[nodiscard]] InputState Update();

    static void ScrollCallback(GLFWwindow* window, double xOffset, double yOffset);

private:
    GLFWwindow* _mainWindow{};

    glm::dvec2 _lastMousePos{};

    float _scrollDelta{};
};
