#version 460 core
#include "../Common/Bindings.h"
#include "../Common/ComputeGroups.h"
#include "SortableFloat.glsl"
#include "WrittenObject.glsl"

// Gives the meshes the boxes that ParticleVertices.glsl found for their vertices, so that they are culled where they are in this frame. An
// invocation for each object.

layout (local_size_x = GroupSize) in;

layout (std430, binding = VertexWriterObjectBinding) readonly buffer Objects { WrittenObject objects[]; };
layout (std430, binding = VertexWriterBoundsBinding) readonly buffer Bounds { uint bounds[]; };

// As VE::Mesh::BoundsData.
struct MeshBounds {
    vec4 Min;
    vec4 Max;
};

layout (std430, binding = VertexWriterMeshBoundsBinding) writeonly buffer MeshBoundsBuffer { MeshBounds meshBounds[]; };

// As StoreConstants of ParticleVertexWriter.cpp; the block is the push constants of the pipeline.
layout (std140, push_constant) uniform PushConstants {
    uint ObjectCount;
};

vec4 ReadCorner(const uint first) {
    return vec4(FromSortable(bounds[first]), FromSortable(bounds[first + 1u]), FromSortable(bounds[first + 2u]), 0.0);
}

void main() {
    const uint object = gl_GlobalInvocationID.x;
    if (object < ObjectCount) {
        meshBounds[objects[object].MeshIndex] = MeshBounds(ReadCorner(6u * object), ReadCorner(6u * object + 3u));
    }
}
