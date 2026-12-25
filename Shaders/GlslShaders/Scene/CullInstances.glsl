#version 460 core
#include "../Common/Bindings.h"
#include "../Common/ComputeGroups.h"
#include "../Common/Quaternion.glsl"
#include "../Common/SceneConstants.h"
#include "../Common/SceneData.glsl"

// Finds the instances inside a frustum that the layer of the view draws: each one is appended to the visible instances of its
// drawable (a mesh with a material), and counted in the draw command of its drawable. See GpuScene.

layout (local_size_x = GroupSize) in;

struct DrawCommand {
    uint IndexCount;
    uint InstanceCount;
    uint FirstIndex;
    int BaseVertex;
    uint BaseInstance;
};

layout (std430, binding = SceneInstanceBinding) readonly buffer InstanceBuffer {
    InstanceData instances[];
};

layout (std430, binding = SceneVisibleInstanceBinding) writeonly buffer VisibleInstanceBuffer {
    uint visibleInstances[];
};

layout (std430, binding = SceneDrawableInfoBinding) readonly buffer DrawableInfoBuffer {
    DrawableInfo drawableInfos[];
};

// As VE::Mesh::BoundsData.
struct MeshBounds {
    vec4 Min;
    vec4 Max;
};

layout (std430, binding = SceneMeshBoundsBinding) readonly buffer MeshBoundsBuffer {
    MeshBounds meshBounds[];
};

layout (std430, binding = SceneCommandBinding) buffer CommandBuffer {
    DrawCommand commands[];
};

// As CullConstants of GpuScene.cpp; the block is the push constants of the pipeline.
layout (std140, push_constant) uniform PushConstants {
    // Normal and distance, pointing inwards.
    vec4 Planes[6];
    uint InstanceCount;
    // The bit of the layer of the view.
    uint LayerBit;
};

void main() {
    uint instanceIndex = gl_GlobalInvocationID.x;
    if (instanceIndex >= InstanceCount) {
        return;
    }
    InstanceData instance = instances[instanceIndex];
    if ((instance.HiddenLayers & LayerBit) != 0u) {
        return;
    }
    DrawableInfo drawableInfo = drawableInfos[instance.DrawableID];
    if (drawableInfo.CommandIndex == NoCommand) {
        return;
    }

    // World space box of the rotated local box.
    vec4 rotation = instance.WorldRotation;
    MeshBounds bounds = meshBounds[drawableInfo.MeshIndex];
    vec3 center = Rotate(rotation, 0.5 * (bounds.Min.xyz + bounds.Max.xyz) * instance.WorldScale) + instance.WorldPosition;
    vec3 localExtent = 0.5 * (bounds.Max.xyz - bounds.Min.xyz) * abs(instance.WorldScale);
    vec3 extent = abs(Rotate(rotation, vec3(1.0, 0.0, 0.0))) * localExtent.x +
                  abs(Rotate(rotation, vec3(0.0, 1.0, 0.0))) * localExtent.y +
                  abs(Rotate(rotation, vec3(0.0, 0.0, 1.0))) * localExtent.z;

    for (int i = 0; i < 6; ++i) {
        // Distance of the corner of the box that is the most inside.
        if (dot(Planes[i].xyz, center) + dot(abs(Planes[i].xyz), extent) + Planes[i].w < 0.0) {
            return;
        }
    }

    uint visibleIndex = atomicAdd(commands[drawableInfo.CommandIndex].InstanceCount, 1u);
    visibleInstances[drawableInfo.BaseInstance + visibleIndex] = instanceIndex;
}
