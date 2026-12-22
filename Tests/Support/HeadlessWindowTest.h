#pragma once

#include "GlfwInput.h"

#include <gtest/gtest.h>

/**
 * \brief Gives a test a window without a display nor a GPU, whose input comes only from the test.
 */
class HeadlessWindowTest : public testing::Test {
protected:
#pragma region Setup

    void SetUp() override;

    void TearDown() override;

#pragma endregion

    /**
     * \brief The window, which has the focus.
     */
    GLFWwindow* Window{};
};
