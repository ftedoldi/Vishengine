#version 460 core
#include "../Common/Bindings.h"
#include "../Common/ComputeGroups.h"
#include "../Common/SceneData.glsl"

// Writes the copies of a mesh whose places are on the GPU as instances of the scene, which are then culled and drawn as the ones of the
// entities. See SceneCopies.

layout (local_size_x = GroupSize) in;

// xyz: where each place is, and where it was.
layout (std430, binding = CopyPlaceBinding) readonly buffer Places { vec4 places[]; };
layout (std430, binding = CopyPreviousPlaceBinding) readonly buffer PreviousPlaces { vec4 previousPlaces[]; };

layout (std430, binding = SceneInstanceBinding) writeonly buffer InstanceBuffer {
    InstanceData instances[];
};

// As CopyConstants of SceneCopies.cpp; the block is the push constants of the pipeline.
layout (std140, push_constant) uniform PushConstants {
    // Where the origin of the places is, in the world.
    vec3 Origin;
    // How far from where it was to where it is each copy is drawn.
    float Alpha;
    float Scale;
    uint FirstPlace;
    uint FirstInstance;
    uint Count;
    uint DrawableID;
    uint HiddenLayers;
};

void main() {
    const uint copy = gl_GlobalInvocationID.x;
    if (copy >= Count) {
        return;
    }
    const vec3 place = mix(previousPlaces[FirstPlace + copy].xyz, places[FirstPlace + copy].xyz, Alpha) + Origin;
    instances[FirstInstance + copy] = InstanceData(vec4(place, Scale), vec4(0.0, 0.0, 0.0, 1.0), DrawableID, HiddenLayers, 0u, 0u);
}
