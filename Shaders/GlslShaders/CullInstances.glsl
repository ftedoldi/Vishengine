#version 460 core
#include "Bindings.h"

// Finds the instances inside a frustum: each one is appended to the visible instances of its drawable (a mesh with a
// material), and counted in the draw command of its drawable. See GpuScene.

#define NO_COMMAND 0xFFFFFFFFu

layout (local_size_x = 64) in;

struct InstanceData {
    vec4 WorldPositionAndScale;
    vec4 WorldRotation;
    uint DrawableID;
    uint Padding0;
    uint Padding1;
    uint Padding2;
};

struct DrawableInfo {
    vec4 BoundsCenter;
    vec4 BoundsExtent;
    uint CommandIndex;
    uint BaseInstance;
    uint MaterialIndex;
    uint Padding;
};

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

layout (std430, binding = SceneCommandBinding) buffer CommandBuffer {
    DrawCommand commands[];
};

// As CullConstants of GpuScene.cpp; the binding is PushConstantsBinding of Bindings.h. Vulkan will read the block as push constants.
layout (std140, binding = PushConstantsBinding) uniform PushConstants {
    // Normal and distance, pointing inwards.
    vec4 Planes[6];
    uint InstanceCount;
};

vec3 RotateVectorByQuaternion(vec4 quaternion, vec3 vector) {
    return vector + 2.0 * cross(quaternion.xyz, cross(quaternion.xyz, vector) + quaternion.w * vector);
}

void main() {
    uint instanceIndex = gl_GlobalInvocationID.x;
    if (instanceIndex >= InstanceCount) {
        return;
    }
    InstanceData instance = instances[instanceIndex];
    DrawableInfo drawableInfo = drawableInfos[instance.DrawableID];
    if (drawableInfo.CommandIndex == NO_COMMAND) {
        return;
    }

    // World space box of the rotated local box.
    float scale = instance.WorldPositionAndScale.w;
    vec4 rotation = instance.WorldRotation;
    vec3 center = RotateVectorByQuaternion(rotation, drawableInfo.BoundsCenter.xyz * scale) + instance.WorldPositionAndScale.xyz;
    vec3 localExtent = drawableInfo.BoundsExtent.xyz * abs(scale);
    vec3 extent = abs(RotateVectorByQuaternion(rotation, vec3(1.0, 0.0, 0.0))) * localExtent.x +
                  abs(RotateVectorByQuaternion(rotation, vec3(0.0, 1.0, 0.0))) * localExtent.y +
                  abs(RotateVectorByQuaternion(rotation, vec3(0.0, 0.0, 1.0))) * localExtent.z;

    for (int i = 0; i < 6; ++i) {
        // Distance of the corner of the box that is the most inside.
        if (dot(Planes[i].xyz, center) + dot(abs(Planes[i].xyz), extent) + Planes[i].w < 0.0) {
            return;
        }
    }

    uint visibleIndex = atomicAdd(commands[drawableInfo.CommandIndex].InstanceCount, 1u);
    visibleInstances[drawableInfo.BaseInstance + visibleIndex] = instanceIndex;
}
