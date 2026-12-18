#version 460 core

#include "DebugLineConstants.glsl"

out vec4 FragColor;

void main() {
    FragColor = vec4(DebugColor, 1.0);
}
