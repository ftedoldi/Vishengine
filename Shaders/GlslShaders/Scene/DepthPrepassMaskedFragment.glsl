#version 460 core
#include "../Common/SceneMaterials.glsl"
#include "NormalEncoding.glsl"

// The masked surfaces. The alpha says how many samples of the pixel are drawn (alpha to coverage), so that the edges of what is cut out
// are smooth: Real-Time Rendering, 4th edition, section 6.6.

layout (location = 0) in vec2 TexCoord;
layout (location = 1) in vec3 NormalViewDirection;
layout (location = 2) flat in uint MaterialIndex;

layout (location = 0) out vec4 Normal;

void main() {
    const float coverage = FindCoverage(ReadDiffuse(materials[MaterialIndex], TexCoord).a);
    if (coverage <= 0.0) {
        discard;
    }
    Normal = vec4(EncodeNormal(gl_FrontFacing ? NormalViewDirection : -NormalViewDirection), coverage);
}
