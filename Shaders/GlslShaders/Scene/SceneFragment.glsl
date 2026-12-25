#version 460 core
#include "SceneShading.glsl"

// The opaque surfaces, only where the prepass drew their depths: what is hidden is not lit.

layout (location = 0) out vec4 FragColor;

void main() {
    FragColor = vec4(Shade(ReadDiffuse().rgb), 1.0);
}
