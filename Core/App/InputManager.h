#pragma once

#include "Resources/InputState.h"

#include "glm/glm.hpp"

#include <GLFW/glfw3.h>

/**
 * \brief Reads the keyboard and the mouse of a window. The systems only see the InputState of the frame.
 */
class InputManager {
public:
    /**
     * \brief Begins to read the input of a window.
     * \param window The window. It outlives the input manager.
     */
    explicit InputManager(GLFWwindow* window);

    /**
     * \brief Reads the input.
     * \return The input as it is now, with the movement of the mouse since the last call. The events of the mouse
     *  buttons and of the wheel are not in it.
     */
    [[nodiscard]] InputState Update();

private:
    GLFWwindow* _mainWindow{};

    glm::dvec2 _lastMousePos{};
};
