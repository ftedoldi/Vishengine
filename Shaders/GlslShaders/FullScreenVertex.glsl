#version 460 core

// A triangle that covers the whole view, drawn with 3 vertices and no vertex buffer. See Docs/FrustumCullingView.md.

out vec2 TexCoords;

void main() {
    // (0, 0), (2, 0), (0, 2): the part inside the view goes from 0 to 1.
    const vec2 corner = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2);
    TexCoords = corner;
    gl_Position = vec4(corner * 2.0 - 1.0, 0.0, 1.0);
}
