#version 450

// What a compute shader wrote: one vec4 for each vertex.
layout (std430, binding = 0) readonly buffer Corners {
    vec4 corners[];
};

void main() {
    gl_Position = corners[gl_VertexIndex];
}
