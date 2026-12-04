#include "GlfwInput.h"

namespace GlfwInput {

void Press(GLFWwindow* const window, const int key) {
    _glfwInputKey(window, key, 0, GLFW_PRESS, 0);
}

void Release(GLFWwindow* const window, const int key) {
    _glfwInputKey(window, key, 0, GLFW_RELEASE, 0);
}

void PressMouse(GLFWwindow* const window, const int button) {
    _glfwInputMouseClick(window, button, GLFW_PRESS, 0);
}

void ReleaseMouse(GLFWwindow* const window, const int button) {
    _glfwInputMouseClick(window, button, GLFW_RELEASE, 0);
}

void Scroll(GLFWwindow* const window, const double yOffset) {
    _glfwInputScroll(window, 0.0, yOffset);
}

}
