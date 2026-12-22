#version 450

layout (location = 0) out vec2 uv;

layout (std140, push_constant) uniform PushConstants {
    vec4 color;
    float depth;
    float lod;
};

// One triangle that covers all the target: the corners are found from the number of the vertex.
void main() {
    const vec2 corner = vec2((gl_VertexIndex << 1) & 2, gl_VertexIndex & 2);
    uv = corner;
    gl_Position = vec4(corner * 2.0 - 1.0, depth, 1.0);
}
