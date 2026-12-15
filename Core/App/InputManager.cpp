#include "InputManager.h"

#include <cstddef>

InputManager::InputManager(GLFWwindow* const window) : _mainWindow{window} {
    double x{};
    double y{};
    glfwGetCursorPos(_mainWindow, &x, &y);
    _lastMousePos = {x, y};
}

InputState InputManager::Update() {
    InputState state{};
    for (int key{GLFW_KEY_SPACE}; key <= GLFW_KEY_LAST; ++key) {
        state.Keys[static_cast<std::size_t>(key)] = glfwGetKey(_mainWindow, key) == GLFW_PRESS;
    }
    for (int button{0}; button <= GLFW_MOUSE_BUTTON_LAST; ++button) {
        state.MouseButtons[static_cast<std::size_t>(button)] = glfwGetMouseButton(_mainWindow, button) == GLFW_PRESS;
    }

    double x{};
    double y{};
    glfwGetCursorPos(_mainWindow, &x, &y);
    state.MouseDelta = {static_cast<float>(x - _lastMousePos.x), static_cast<float>(y - _lastMousePos.y)};
    _lastMousePos = {x, y};
    return state;
}
