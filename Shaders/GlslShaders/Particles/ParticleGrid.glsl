#version 460 core
#include "../Common/Bindings.h"
#include "../Common/ComputeGroups.h"

// Puts the particles that collide and have something to touch in the grid, all at once. The table must hold NoParticle
// everywhere before. See ParticleCells.glsl.

layout (local_size_x = GroupSize) in;

#include "ParticleStep.glsl"

// xyz: position. w: inverse mass, 0 for a fixed particle.
layout (std430, binding = ParticlePositionBinding) readonly buffer Positions { vec4 positions[]; };
// xyz: velocity. w: radius, 0 for a particle that does not collide.
layout (std430, binding = ParticleVelocityBinding) readonly buffer Velocities { vec4 velocities[]; };

#include "ParticleCells.glsl"

void main() {
    const uint particle = gl_GlobalInvocationID.x;
    if (particle >= ParticleCount || !IsCandidate(particle, velocities[particle].w)) {
        return;
    }
    // Whoever was the first is the next of this one: the others that are doing the same do not see a list without it.
    contactData[ContactDataSize * particle + NextInSlotOffset] = atomicExchange(heads[SlotOf(CellOf(positions[particle].xyz))], particle);
}
