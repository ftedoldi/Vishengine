#pragma once

// Sent by the window through the dispatcher, always with enqueue(): GLFW raises them in the middle of glfwPollEvents(), and they
// are delivered at the beginning of the next frame (see Engine).
namespace WindowsEvents {

// The systems find it in InputState.
struct MousePressedEvent {
    int Button{};

    int Action{};

    float XMousePosition{};

    float YMousePosition{};
};

// The systems find the sum of them in InputState.
struct MouseScrolledEvent {
    // Positive when the wheel is turned away from the user.
    float YOffset{};
};

}
