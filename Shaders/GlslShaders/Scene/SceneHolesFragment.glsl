#version 460 core
#include "SceneShading.glsl"

// What has holes in its texture. The alpha says how many samples of the pixel are drawn (alpha to coverage), so that the edges of the holes
// are smooth: Real-Time Rendering, 4th edition, section 6.6.

layout (location = 0) out vec4 FragColor;

void main() {
    const vec4 diffuse = ReadDiffuse();
    // From none to all of them in a pixel, around where the alpha is the one of a hole.
    const float drawn = clamp((diffuse.a - HoleAlpha) / max(fwidth(diffuse.a), 1e-4) + 0.5, 0.0, 1.0);
    if (drawn <= 0.0) {
        discard;
    }
    FragColor = vec4(Shade(diffuse.rgb), drawn);
}
