#version 460 core
#include "NormalEncoding.glsl"

// Where the opaque surfaces face. Their depths are written beside it.

// All that DepthPrepassVertex.glsl gives, also what only the masked surfaces read.
layout (location = 0) in vec2 TexCoord;
layout (location = 1) in vec3 NormalViewDirection;
layout (location = 2) flat in uint MaterialIndex;

layout (location = 0) out vec4 Normal;

void main() {
    // The back of a triangle is only drawn for a two-sided material: it faces its own side.
    Normal = vec4(EncodeNormal(gl_FrontFacing ? NormalViewDirection : -NormalViewDirection), 1.0);
}
