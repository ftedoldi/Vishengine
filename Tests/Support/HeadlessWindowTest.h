#pragma once

#include "GlfwInput.h"

#include <gtest/gtest.h>

// A window of GLFW's "null" platform: no display, no GPU, and input comes only from the test.
class HeadlessWindowTest : public testing::Test {
protected:
    void SetUp() override {
        glfwInitHint(GLFW_PLATFORM, GLFW_PLATFORM_NULL);
        ASSERT_TRUE(glfwInit());
        glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
        Window = glfwCreateWindow(800, 600, "Headless", nullptr, nullptr);
        ASSERT_NE(Window, nullptr);
        glfwFocusWindow(Window);
        glfwSetCursorPos(Window, 0.0, 0.0);
    }

    void TearDown() override {
        glfwTerminate();
        glfwInitHint(GLFW_PLATFORM, GLFW_ANY_PLATFORM);
    }

    GLFWwindow* Window{};
};
