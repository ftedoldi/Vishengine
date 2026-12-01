#pragma once

// Sent by the window through the dispatcher, always with enqueue(): GLFW raises them in the middle of glfwPollEvents(), and they
// are delivered at the beginning of the next frame (see Engine).
namespace WindowsEvents {

struct FrameBufferSizeChangedEvent {
    float Width{};

    float Height{};
};

struct KeyPressedEvent {
    int Key{};

    int Scancode{};

    int Action{};

    int Mods{};
};

struct MouseMovedEvent {
    double XMousePosition{};

    double YMousePosition{};
};

// Also a component: for the systems it is an entity that lasts one frame (see DestroyEventsSystem).
struct MousePressedEvent {
    int Button{};

    int Action{};

    float XMousePosition{};

    float YMousePosition{};
};

}