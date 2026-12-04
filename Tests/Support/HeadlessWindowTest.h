#pragma once

#include "GlfwInput.h"

#include <gtest/gtest.h>

// A window of GLFW's "null" platform: no display, no GPU, and input comes only from the test.
class HeadlessWindowTest : public testing::Test {
protected:
#pragma region Setup

    void SetUp() override;

    void TearDown() override;

#pragma endregion

    GLFWwindow* Window{};
};
