// The instances of GpuScene, for the shaders that draw them: the same layout as in GpuScene.cpp (std430).

#include "Bindings.h"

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
    // In the materials of SceneMaterials.glsl.
    uint MaterialIndex;
    uint Padding;
};

layout (std430, binding = SceneInstanceBinding) readonly buffer InstanceBuffer {
    InstanceData instances[];
};

// Filled by CullInstances.glsl.
layout (std430, binding = SceneVisibleInstanceBinding) readonly buffer VisibleInstanceBuffer {
    uint visibleInstances[];
};

layout (std430, binding = SceneDrawableInfoBinding) readonly buffer DrawableInfoBuffer {
    DrawableInfo drawableInfos[];
};

// The index in instances of the one this vertex is of.
uint FindInstance() {
    // Counted from the first instance of the draw command: that number is already added.
    return visibleInstances[gl_InstanceIndex];
}

vec3 RotateVectorByQuaternion(vec4 quaternion, vec3 vector) {
    return vector + 2.0 * cross(quaternion.xyz, cross(quaternion.xyz, vector) + quaternion.w * vector);
}

// Where a point of the mesh of an instance is in the world.
vec3 ToWorld(InstanceData instance, vec3 position) {
    return RotateVectorByQuaternion(instance.WorldRotation, position * instance.WorldPositionAndScale.w) + instance.WorldPositionAndScale.xyz;
}
