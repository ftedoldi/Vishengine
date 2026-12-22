#version 460 core

// A triangle that covers the whole view, drawn with 3 vertices and no vertex buffer. See Docs/FrustumCullingView.md.

layout (location = 0) out vec2 TexCoords;

void main() {
    // (0, 0), (2, 0), (0, 2): the part inside the view goes from 0 to 1.
    const vec2 corner = vec2((gl_VertexIndex << 1) & 2, gl_VertexIndex & 2);
    // An image is drawn with y up and stored from its top row: the row is counted from there.
    TexCoords = vec2(corner.x, 1.0 - corner.y);
    gl_Position = vec4(corner * 2.0 - 1.0, 0.0, 1.0);
}
