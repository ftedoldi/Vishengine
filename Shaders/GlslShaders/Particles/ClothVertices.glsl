#version 460 core
#include "ParticleVertices.glsl"

// Moves the vertices of the meshes of the cloths where their particles are drawn, with the normals of the surface they make. An
// invocation for each vertex (x), which is a particle, of each cloth (y).

layout (local_size_x = GroupSize) in;

void main() {
    const uint cloth = FirstObject + gl_GlobalInvocationID.y;
    const uint vertex = gl_GlobalInvocationID.x;
    if (vertex >= objects[cloth].ParticleCount) {
        return;
    }
    // Row after row.
    const uint columns = objects[cloth].Columns;
    const uint rows = objects[cloth].ParticleCount / columns;
    const uint column = vertex % columns;
    const uint row = vertex / columns;

    // The direction that the rows and the columns turn around here: from the vertex before to the one after, or from the vertex
    // itself where there is none.
    const vec3 alongX = FindDrawn(cloth, row * columns + min(column + 1, columns - 1)) - FindDrawn(cloth, row * columns + (column > 0 ? column - 1 : 0));
    const vec3 alongZ = FindDrawn(cloth, min(row + 1, rows - 1) * columns + column) - FindDrawn(cloth, (row > 0 ? row - 1 : 0) * columns + column);
    const vec3 turnedAround = cross(alongZ, alongX);
    const float turnedAroundLength = length(turnedAround);
    // Folded onto itself there: no direction is better than another.
    const vec3 normal = turnedAroundLength > 0.0 ? turnedAround / turnedAroundLength : vec3(0.0, 1.0, 0.0);
    WriteVertex(cloth, vertex, FindDrawn(cloth, vertex), normal);
}
