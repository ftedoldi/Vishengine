#version 460 core

// The color of the debug lines of the particles. See ParticleLineDrawer.

#include "ParticleLineConstants.glsl"

layout (location = 0) out vec4 FragColor;

void main() {
    FragColor = vec4(DebugColor, 1.0);
}
