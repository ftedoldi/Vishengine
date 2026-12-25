#version 460 core
#include "../Common/Bindings.h"
#include "../Common/ComputeGroups.h"

// Once in a step: which particles of the objects have something to touch. Run twice: mark the regions, then look at them.
// See Docs/Physics.md.

layout (local_size_x = GroupSize) in;

#include "ParticleStep.glsl"

// xyz: position. w: inverse mass, 0 for a fixed particle.
layout (std430, binding = ParticlePositionBinding) readonly buffer Positions { vec4 positions[]; };
// xyz: velocity. w: radius, 0 for a particle that does not collide.
layout (std430, binding = ParticleVelocityBinding) readonly buffer Velocities { vec4 velocities[]; };
// For each slot: the smallest and the largest group that marked it. The largest number and 0 before any does.
layout (std430, binding = ParticleRegionBinding) buffer Regions { uint regions[]; };

#include "ParticleCells.glsl"

// As RegionConstants of GpuContacts.cpp; the block is the push constants of the pipeline.
layout (std140, push_constant) uniform PushConstants {
    // 1 in the first run, 0 in the second. A bool has no layout in a block for Vulkan.
    uint IsMarking;
};

// Along each axis, at most. Beyond them a particle is looked for around where it is.
const float MaxRegionsReached = 1.5;

void main() {
    const bool isMarking = IsMarking != 0u;
    const uint particle = gl_GlobalInvocationID.x;
    if (particle >= ParticleCount) {
        return;
    }
    const vec4 velocityAndRadius = velocities[particle];
    if (velocityAndRadius.w <= 0.0) {
        return;
    }
    const uint group = contactData[ContactDataSize * particle + GroupOffset] & GroupMask;
    if (!isMarking && group == 0) {
        return;
    }
    // Where it may be during the step, and its radius beyond.
    const float reach = min(velocityAndRadius.w + length(velocityAndRadius.xyz) * StepSeconds + StepSlack, MaxRegionsReached / InverseRegionSize);
    const vec3 position = positions[particle].xyz;
    const ivec3 firstRegion = ivec3(floor((position - reach) * InverseRegionSize));
    const ivec3 lastRegion = ivec3(floor((position + reach) * InverseRegionSize));
    bool isNearOthers = false;
    for (int x = firstRegion.x; x <= lastRegion.x; ++x) {
        for (int y = firstRegion.y; y <= lastRegion.y; ++y) {
            for (int z = firstRegion.z; z <= lastRegion.z; ++z) {
                const uint slot = SlotOf(ivec3(x, y, z));
                if (isMarking) {
                    atomicMin(regions[2 * slot], group);
                    atomicMax(regions[2 * slot + 1], group);
                } else {
                    // Another group, or no group. Two regions may share a slot.
                    isNearOthers = isNearOthers || regions[2 * slot] != group || regions[2 * slot + 1] != group;
                }
            }
        }
    }
    if (!isMarking) {
        const bool isKeptOutOfItsObject = contactData[ContactDataSize * particle + SelfDistanceOffset] != 0u;
        contactData[ContactDataSize * particle + GroupOffset] = group | (isNearOthers || isKeptOutOfItsObject ? CandidateBit : 0u);
    }
}
