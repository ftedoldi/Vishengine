#version 460 core

// Finds, once in a step, which particles of the objects have something to touch in it: the ones that only have the particles of
// their own object around, which they do not collide with, are then left out of the grid and look for nothing. Space is divided
// into regions, much larger than the cells of the grid, hashed into slots as they are. Run twice: the first time every particle
// that collides marks the regions it may be in during the step with its group, the second each particle of an object looks at
// what marked its regions. The particles that collide with everything always look, and so do the ones that are kept out of their
// own object. See GpuParticleSolver.

layout (local_size_x = 64) in;

// xyz: position. w: inverse mass, 0 for a fixed particle.
layout (std430, binding = 0) readonly buffer Positions { vec4 positions[]; };
// xyz: velocity. w: radius, 0 for a particle that does not collide.
layout (std430, binding = 1) readonly buffer Velocities { vec4 velocities[]; };
// Two numbers for each slot: the smallest and the largest group that marked it. The largest number and 0 before any does.
layout (std430, binding = 3) buffer Regions { uint regions[]; };

#include "ParticleCells.glsl"

uniform uint ParticleCount;
// The first run, or the second.
uniform bool IsMarking;
// 1 / the side of a region.
uniform float InverseRegionSize;
uniform float StepSeconds;
// How much further than its velocity says a particle may go in the step: what the gravity adds to it.
uniform float StepSlack;

// The regions that a particle marks along each axis, at the most: one that goes further in a step than these cover is looked
// for around where it is.
const float MaxRegionsReached = 1.5;

void main() {
    const uint particle = gl_GlobalInvocationID.x;
    if (particle >= ParticleCount) {
        return;
    }
    const vec4 velocityAndRadius = velocities[particle];
    if (velocityAndRadius.w <= 0.0) {
        return;
    }
    const uint group = links[LinksPerParticle * particle + LinkGroup] & GroupMask;
    if (!IsMarking && group == 0) {
        return;
    }
    // Where it may be during the step, all of it: as far as it goes, and its radius beyond. Two particles that may touch then
    // mark a same region.
    const float reach = min(velocityAndRadius.w + length(velocityAndRadius.xyz) * StepSeconds + StepSlack, MaxRegionsReached / InverseRegionSize);
    const vec3 position = positions[particle].xyz;
    const ivec3 firstRegion = ivec3(floor((position - reach) * InverseRegionSize));
    const ivec3 lastRegion = ivec3(floor((position + reach) * InverseRegionSize));
    bool isNearOthers = false;
    for (int x = firstRegion.x; x <= lastRegion.x; ++x) {
        for (int y = firstRegion.y; y <= lastRegion.y; ++y) {
            for (int z = firstRegion.z; z <= lastRegion.z; ++z) {
                const uint slot = SlotOf(ivec3(x, y, z));
                if (IsMarking) {
                    atomicMin(regions[2 * slot], group);
                    atomicMax(regions[2 * slot + 1], group);
                } else {
                    // Marked by another group too, or by particles of no group. Two regions may share a slot: some look for
                    // what is not there.
                    isNearOthers = isNearOthers || regions[2 * slot] != group || regions[2 * slot + 1] != group;
                }
            }
        }
    }
    if (!IsMarking) {
        const bool isKeptOutOfItsObject = links[LinksPerParticle * particle + LinkSelfDistance] != 0u;
        links[LinksPerParticle * particle + LinkGroup] = group | (isNearOthers || isKeptOutOfItsObject ? SearchesBit : 0u);
    }
}
