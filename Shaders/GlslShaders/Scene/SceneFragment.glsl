#version 460 core
#include "SceneShading.glsl"

// What is not blended: it hides what is behind, but for its holes.

layout (location = 0) out vec4 FragColor;

void main() {
    const vec4 diffuse = ReadDiffuse();
    if (IsHole(materials[MaterialIndex], diffuse.a)) {
        discard;
    }
    FragColor = vec4(Shade(diffuse.rgb), diffuse.a);
}
