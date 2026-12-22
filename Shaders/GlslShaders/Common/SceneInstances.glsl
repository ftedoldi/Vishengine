// The instances of GpuScene, for the shaders that draw them.

#include "Bindings.h"
#include "Quaternion.glsl"
#include "SceneData.glsl"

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

// Where a point of the mesh of an instance is in the world.
vec3 ToWorld(InstanceData instance, vec3 position) {
    return Rotate(instance.WorldRotation, position * instance.WorldPositionAndScale.w) + instance.WorldPositionAndScale.xyz;
}
