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
    return Rotate(instance.WorldRotation, position * instance.WorldScale) + instance.WorldPosition;
}

// Where a normal of the mesh of an instance points in the world. It stays at right angles to the surface, which is stretched: so it is
// divided by the scale, here times the product of the three numbers, which may be 0.
vec3 ToWorldNormal(InstanceData instance, vec3 normal) {
    const vec3 scale = instance.WorldScale;
    const vec3 stretched = normal * scale.yzx * scale.zxy;
    // Without size along an axis it is flat, and faces that axis: also where the normal had nothing along it.
    if (stretched == vec3(0.0)) {
        return Rotate(instance.WorldRotation, normalize(vec3(equal(scale, vec3(0.0)))));
    }
    return Rotate(instance.WorldRotation, normalize(scale.x * scale.y * scale.z < 0.0 ? -stretched : stretched));
}
