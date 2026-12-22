#version 460 core

// The ends of debug lines that are already in the space of the view. See LineDrawer.

layout (location = 0) in vec3 Position;

layout (location = 0) flat out vec3 LineColor;

// As LineConstants of LineDrawer.cpp.
layout (std140, push_constant) uniform PushConstants {
    // From the space of the view to the screen.
    mat4 Projection;
    vec3 Color;
};

void main() {
    LineColor = Color;
    gl_Position = Projection * vec4(Position, 1.0);
}
