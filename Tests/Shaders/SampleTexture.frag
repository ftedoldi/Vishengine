#version 450

layout (location = 0) in vec2 uv;

layout (location = 0) out vec4 outColor;

// The number of TextureDiffuseBinding in Bindings.h.
layout (binding = 14) uniform sampler2D tex;

layout (std140, push_constant) uniform PushConstants {
    vec4 color;
    float depth;
    float lod;
};

void main() {
    outColor = textureLod(tex, uv, lod);
}
