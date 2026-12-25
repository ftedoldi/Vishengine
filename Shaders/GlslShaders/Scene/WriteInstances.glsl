#version 460 core
#include "../Common/Bindings.h"
#include "../Common/ComputeGroups.h"
#include "../Common/SceneData.glsl"

// Writes the instances of InstancedMeshes whose positions are on the GPU among the ones of the scene, which are then culled and drawn as
// the ones of the entities. See SceneInstancedMeshes.

layout (local_size_x = GroupSize) in;

// xyz: where each instance is, and where it was.
layout (std430, binding = InstancePositionBinding) readonly buffer Positions { vec4 positions[]; };
layout (std430, binding = InstancePreviousPositionBinding) readonly buffer PreviousPositions { vec4 previousPositions[]; };

layout (std430, binding = SceneInstanceBinding) writeonly buffer InstanceBuffer {
    InstanceData instances[];
};

// As InstancingConstants of SceneInstancedMeshes.cpp; the block is the push constants of the pipeline.
layout (std140, push_constant) uniform PushConstants {
    // Where the origin of the positions is, in the world.
    vec3 Origin;
    // How far from where it was to where it is each instance is drawn.
    float Alpha;
    float Scale;
    uint FirstPosition;
    uint FirstInstance;
    uint Count;
    uint DrawableID;
    uint HiddenLayers;
};

void main() {
    const uint index = gl_GlobalInvocationID.x;
    if (index >= Count) {
        return;
    }
    const vec3 position = mix(previousPositions[FirstPosition + index].xyz, positions[FirstPosition + index].xyz, Alpha) + Origin;
    instances[FirstInstance + index] = InstanceData(position, DrawableID, vec4(0.0, 0.0, 0.0, 1.0), vec3(Scale), HiddenLayers);
}
