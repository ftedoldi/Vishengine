#include "HeadlessWindowTest.h"

#pragma region Setup

void HeadlessWindowTest::SetUp() {
    glfwInitHint(GLFW_PLATFORM, GLFW_PLATFORM_NULL);
    ASSERT_TRUE(glfwInit());
    glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
    Window = glfwCreateWindow(800, 600, "Headless", nullptr, nullptr);
    ASSERT_NE(Window, nullptr);
    glfwFocusWindow(Window);
    glfwSetCursorPos(Window, 0.0, 0.0);
}

void HeadlessWindowTest::TearDown() {
    glfwTerminate();
    glfwInitHint(GLFW_PLATFORM, GLFW_ANY_PLATFORM);
}

#pragma endregion
