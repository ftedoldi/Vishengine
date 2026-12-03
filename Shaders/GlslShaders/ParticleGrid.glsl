#version 460 core

// Puts the particles that collide and have something to touch in the grid where they are looked for, in a substep: each becomes
// the first of the list of its slot, all at once. The table must hold NoParticle everywhere before. See ParticleCells.glsl and
// GpuParticleSolver.

layout (local_size_x = 64) in;

// xyz: position. w: inverse mass, 0 for a fixed particle.
layout (std430, binding = 0) readonly buffer Positions { vec4 positions[]; };
// xyz: velocity. w: radius, 0 for a particle that does not collide.
layout (std430, binding = 1) readonly buffer Velocities { vec4 velocities[]; };

#include "ParticleCells.glsl"

uniform uint ParticleCount;

void main() {
    const uint particle = gl_GlobalInvocationID.x;
    if (particle >= ParticleCount || velocities[particle].w <= 0.0 || !Searches(links[4 * particle + LinkGroup])) {
        return;
    }
    // Whoever was the first is the next of this one: the others that are doing the same do not see a list without it.
    links[4 * particle + LinkNext] = atomicExchange(heads[SlotOf(CellOf(positions[particle].xyz))], particle);
}
