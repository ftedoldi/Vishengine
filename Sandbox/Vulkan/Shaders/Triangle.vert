#version 450

layout (location = 0) out vec3 color;

// Written by Corners.comp. There is no vertex buffer: the shader reads the corners as it reads any storage buffer.
layout (std430, binding = 0) readonly buffer Corners {
    vec4 corners[3];
};

const vec3 colors[3] = vec3[](vec3(1.0, 0.0, 0.0), vec3(0.0, 1.0, 0.0), vec3(0.0, 0.0, 1.0));

void main() {
    // gl_VertexIndex is what Vulkan calls the gl_VertexID of OpenGL.
    gl_Position = corners[gl_VertexIndex];
    color = colors[gl_VertexIndex];
}
