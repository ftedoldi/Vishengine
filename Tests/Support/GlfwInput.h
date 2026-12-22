#pragma once

#include <GLFW/glfw3.h>

extern "C" {
/**
 * \brief Reports a key to GLFW as the operating system would, so that a test needs no real keyboard.
 * \param window The window that gets the event.
 * \param key The key, as GLFW names it.
 * \param scancode The number of the key for the platform.
 * \param action Whether the key is pressed, repeated or released.
 * \param mods The modifier keys that are held.
 */
void _glfwInputKey(GLFWwindow* window, int key, int scancode, int action, int mods);

/**
 * \brief Reports a mouse button to GLFW as the operating system would.
 * \param window The window that gets the event.
 * \param button The button, as GLFW names it.
 * \param action Whether the button is pressed or released.
 * \param mods The modifier keys that are held.
 */
void _glfwInputMouseClick(GLFWwindow* window, int button, int action, int mods);

/**
 * \brief Reports a turn of the mouse wheel to GLFW as the operating system would.
 * \param window The window that gets the event.
 * \param xOffset How far it scrolls sideways.
 * \param yOffset How far it scrolls up.
 */
void _glfwInputScroll(GLFWwindow* window, double xOffset, double yOffset);

/**
 * \brief Reports a move of the mouse to GLFW as the operating system would.
 * \param window The window that gets the event.
 * \param xPosition How far the mouse is from the left side of the window, in pixels.
 * \param yPosition How far the mouse is from the top of the window, in pixels.
 */
void _glfwInputCursorPos(GLFWwindow* window, double xPosition, double yPosition);

/**
 * \brief Reports a new size of the framebuffer to GLFW as the operating system would.
 * \param window The window that gets the event.
 * \param width The new width, in pixels.
 * \param height The new height, in pixels.
 */
void _glfwInputFramebufferSize(GLFWwindow* window, int width, int height);

/**
 * \brief Reports to GLFW that a window has to be drawn again, as the operating system would.
 * \param window The window that gets the event.
 */
void _glfwInputWindowDamage(GLFWwindow* window);
}

/**
 * \brief Plays the part of the user on a window, without touching the real mouse and keyboard.
 */
namespace GlfwInput {

/**
 * \brief Presses a key, and holds it.
 * \param window The window that gets the event.
 * \param key The key, as GLFW names it.
 */
void Press(GLFWwindow* window, int key);

/**
 * \brief Releases a key.
 * \param window The window that gets the event.
 * \param key The key, as GLFW names it.
 */
void Release(GLFWwindow* window, int key);

/**
 * \brief Presses a mouse button, and holds it.
 * \param window The window that gets the event.
 * \param button The button, as GLFW names it.
 */
void PressMouse(GLFWwindow* window, int button);

/**
 * \brief Releases a mouse button.
 * \param window The window that gets the event.
 * \param button The button, as GLFW names it.
 */
void ReleaseMouse(GLFWwindow* window, int button);

/**
 * \brief Turns the mouse wheel.
 * \param window The window that gets the event.
 * \param yOffset How far it scrolls up, down when negative.
 */
void Scroll(GLFWwindow* window, double yOffset);

}
