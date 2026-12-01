#include "InputManager.h"

#include <ankerl/unordered_dense.h>

#include <utility>

// GLFW callbacks only know the window (and its user pointer belongs to Window).
static ankerl::unordered_dense::map<GLFWwindow*, InputManager*> s_inputManagers;

InputManager::InputManager(GLFWwindow* const window) : _mainWindow{window} {
    double x{}, y{};
    glfwGetCursorPos(_mainWindow, &x, &y);
    _lastMousePos = {x, y};

    s_inputManagers[_mainWindow] = this;
    glfwSetScrollCallback(_mainWindow, &InputManager::ScrollCallback);
}

InputManager::~InputManager() {
    // The callback stays: the window may no longer exist. It may also have been taken over by another input manager.
    if (const auto it{s_inputManagers.find(_mainWindow)}; it != s_inputManagers.end() && it->second == this) {
        s_inputManagers.erase(it);
    }
}

InputState InputManager::Update() {
    InputState state{};
    for (int key{GLFW_KEY_SPACE}; key <= GLFW_KEY_LAST; ++key) {
        state.Keys[static_cast<std::size_t>(key)] = glfwGetKey(_mainWindow, key) == GLFW_PRESS;
    }
    for (int button{0}; button <= GLFW_MOUSE_BUTTON_LAST; ++button) {
        state.MouseButtons[static_cast<std::size_t>(button)] = glfwGetMouseButton(_mainWindow, button) == GLFW_PRESS;
    }

    double x{}, y{};
    glfwGetCursorPos(_mainWindow, &x, &y);
    state.MouseDelta = {static_cast<float>(x - _lastMousePos.x), static_cast<float>(y - _lastMousePos.y)};
    _lastMousePos = {x, y};

    state.ScrollDelta = std::exchange(_scrollDelta, 0.f);
    return state;
}

void InputManager::ScrollCallback(GLFWwindow* window, double, const double yOffset) {
    if (const auto it{s_inputManagers.find(window)}; it != s_inputManagers.end()) {
        it->second->_scrollDelta += static_cast<float>(yOffset);
    }
}
