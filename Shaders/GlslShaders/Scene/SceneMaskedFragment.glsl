#version 460 core
#include "SceneShading.glsl"

// The masked surfaces, only where the prepass drew their depths. The depth is not enough to know what is cut out: a surface behind may have
// the same one, as a wall with shutters on it.

layout (location = 0) out vec4 FragColor;

void main() {
    const vec4 diffuse = ReadDiffuse();
    if (FindCoverage(diffuse.a) <= 0.0) {
        discard;
    }
    FragColor = vec4(Shade(diffuse.rgb), 1.0);
}
