#version 460 core
#include "SceneShading.glsl"

// What hides all that is behind it: nothing is discarded here, so that the GPU can compare the depths before it shades.

layout (location = 0) out vec4 FragColor;

void main() {
    FragColor = vec4(Shade(ReadDiffuse().rgb), 1.0);
}
