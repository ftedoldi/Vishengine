#version 460 core
#include "Bindings.h"

// Moves the vertices of the meshes of the cloths where their particles are drawn, with the normals of the surface they make, and
// finds the box that holds the vertices of each cloth. An invocation for each vertex (x) of each cloth (y). See ClothVertexWriter.

layout (local_size_x = 64) in;

struct Cloth {
    // From the space of the particles to the one of the vertices of the mesh.
    mat4 particleToVertex;
    uint firstParticle;
    // As many as its particles: row after row, columns in each row.
    uint vertexCount;
    uint columns;
    // Its first vertex in the buffers of the meshes.
    uint baseVertex;
};

// xyz: where each particle is after the last step of the physics, and where it was before it.
layout (std430, binding = ClothWriterPositionBinding) readonly buffer Positions { vec4 positions[]; };
layout (std430, binding = ClothWriterPreviousPositionBinding) readonly buffer PreviousPositions { vec4 previousPositions[]; };
layout (std430, binding = ClothWriterClothBinding) readonly buffer Cloths { Cloth cloths[]; };
// Three floats for each vertex of all the meshes: a vec3 would take four.
layout (std430, binding = ClothWriterVertexBinding) writeonly buffer Vertices { float vertices[]; };
layout (std430, binding = ClothWriterNormalBinding) writeonly buffer Normals { float normals[]; };
// Six numbers for each cloth: the smallest x, y, z of its vertices and the largest ones, as the unsigned integers that Sortable()
// makes of them, so that many invocations can look for them at once with atomicMin and atomicMax.
layout (std430, binding = ClothWriterBoundsBinding) buffer Bounds { uint bounds[]; };

// As WriteConstants of ClothVertexWriter.cpp; the binding is PushConstantsBinding of Bindings.h. Vulkan will read the block as push constants.
layout (std140, binding = PushConstantsBinding) uniform PushConstants {
    // How far from where the particles were to where they are they are drawn.
    float Alpha;
    // The cloth of the invocations with y = 0.
    uint FirstCloth;
};

// An unsigned integer that is larger when the float is: the bits of a positive float already are, after the ones of the negative
// floats, which are the other way around.
uint Sortable(const float value) {
    const uint bits = floatBitsToUint(value);
    return (bits & 0x80000000u) != 0u ? ~bits : bits | 0x80000000u;
}

vec3 VertexAt(const uint cloth, const uint column, const uint row) {
    const uint particle = cloths[cloth].firstParticle + row * cloths[cloth].columns + column;
    const vec3 position = mix(previousPositions[particle].xyz, positions[particle].xyz, Alpha);
    return (cloths[cloth].particleToVertex * vec4(position, 1.0)).xyz;
}

void main() {
    const uint cloth = FirstCloth + gl_GlobalInvocationID.y;
    const uint vertex = gl_GlobalInvocationID.x;
    if (vertex >= cloths[cloth].vertexCount) {
        return;
    }
    const uint columns = cloths[cloth].columns;
    const uint rows = cloths[cloth].vertexCount / columns;
    const uint column = vertex % columns;
    const uint row = vertex / columns;

    const vec3 position = VertexAt(cloth, column, row);
    // The direction that the rows and the columns turn around here: from the vertex before to the one after, or from the vertex
    // itself where there is none.
    const vec3 alongX = VertexAt(cloth, min(column + 1, columns - 1), row) - VertexAt(cloth, column > 0 ? column - 1 : 0, row);
    const vec3 alongZ = VertexAt(cloth, column, min(row + 1, rows - 1)) - VertexAt(cloth, column, row > 0 ? row - 1 : 0);
    const vec3 turnedAround = cross(alongZ, alongX);
    const float turnedAroundLength = length(turnedAround);
    // Folded onto itself there: no direction is better than another.
    const vec3 normal = turnedAroundLength > 0.0 ? turnedAround / turnedAroundLength : vec3(0.0, 1.0, 0.0);

    const uint written = 3 * (cloths[cloth].baseVertex + vertex);
    for (uint axis = 0; axis < 3; ++axis) {
        vertices[written + axis] = position[axis];
        normals[written + axis] = normal[axis];
        atomicMin(bounds[6 * cloth + axis], Sortable(position[axis]));
        atomicMax(bounds[6 * cloth + 3 + axis], Sortable(position[axis]));
    }
}
