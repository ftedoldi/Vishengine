#version 450

layout (location = 0) out vec4 outColor;

layout (std140, push_constant) uniform PushConstants {
    vec4 color;
    float depth;
    float lod;
};

void main() {
    outColor = color;
}
