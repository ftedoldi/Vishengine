#version 460 core

// The color of the debug lines, of LineDrawer and of ParticleLineDrawer.

layout (location = 0) flat in vec3 LineColor;

layout (location = 0) out vec4 FragColor;

void main() {
    FragColor = vec4(LineColor, 1.0);
}
