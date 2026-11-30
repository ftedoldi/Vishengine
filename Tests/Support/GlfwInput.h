#pragma once

#include <GLFW/glfw3.h>

// GLFW's internal event entry points (Libs/glfw/src/internal.h), which the platform backends call when the OS reports an
// event. Calling them directly simulates user input without touching the real mouse and keyboard.
// GLFWwindow* and the internal _GLFWwindow* point to the same object.
extern "C" {
void _glfwInputKey(GLFWwindow* window, int key, int scancode, int action, int mods);
void _glfwInputMouseClick(GLFWwindow* window, int button, int action, int mods);
void _glfwInputScroll(GLFWwindow* window, double xOffset, double yOffset);
void _glfwInputCursorPos(GLFWwindow* window, double xPosition, double yPosition);
void _glfwInputFramebufferSize(GLFWwindow* window, int width, int height);
void _glfwInputWindowDamage(GLFWwindow* window);
}

namespace GlfwInput {

inline void Press(GLFWwindow* const window, const int key) { _glfwInputKey(window, key, 0, GLFW_PRESS, 0); }
inline void Release(GLFWwindow* const window, const int key) { _glfwInputKey(window, key, 0, GLFW_RELEASE, 0); }
inline void PressMouse(GLFWwindow* const window, const int button) { _glfwInputMouseClick(window, button, GLFW_PRESS, 0); }
inline void ReleaseMouse(GLFWwindow* const window, const int button) { _glfwInputMouseClick(window, button, GLFW_RELEASE, 0); }
inline void Scroll(GLFWwindow* const window, const double yOffset) { _glfwInputScroll(window, 0.0, yOffset); }

}
