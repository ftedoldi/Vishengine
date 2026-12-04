#version 460 core

// The end of a substep when particles can touch each other, for each particle: the contacts that ParticleContacts.glsl pushed it
// out of set its speed along their normals, the ones with the other particles and then the ones with the planes and the solids. All the
// particles at once, each from what the others were doing before any of this. See GpuParticleSolver.

layout (local_size_x = 64) in;

// What ParticleContacts.glsl left of each particle.
struct MovedParticle {
    // xyz: its velocity, with what stopped it in this substep. w: its radius.
    vec4 Velocity;
    // xyz: how much the other particles moved it.
    vec4 Push;
    // xyz: the speeds that its contacts with the other particles want along their normals, shared as the contacts are.
    vec4 Wanted;
    // xyz: how much its motion was changed in this substep, by the constraints and by the other particles: before the colliders.
    vec4 Correction;
};

// Where the particles were before the contacts pushed them, which is where the contacts are found again. w: inverse mass.
layout (std430, binding = 0) readonly buffer Positions { vec4 positions[]; };
// xyz: velocity, the one of the free motion until this shader writes it. w: radius.
layout (std430, binding = 1) buffer Velocities { vec4 velocities[]; };
layout (std430, binding = 3) readonly buffer MovedParticles { MovedParticle moved[]; };

// Not from velocities, which the others are writing.
#define RadiusOf(particle) moved[particle].Velocity.w

#include "ParticleColliders.glsl"
#include "ParticleCells.glsl"
#include "ParticlePairs.glsl"

uniform uint ParticleCount;

void main() {
    const uint particle = gl_GlobalInvocationID.x;
    if (particle >= ParticleCount) {
        return;
    }
    const vec4 positionAndWeight = positions[particle];
    // A fixed particle: nothing moves it.
    if (positionAndWeight.w == 0.0) {
        return;
    }
    const MovedParticle own = moved[particle];
    const float radius = own.Velocity.w;
    vec3 velocity = own.Velocity.xyz;

    // The contacts with the other particles, if it had any: what each wanted, less what the two are doing.
    if (links[LinksPerParticle * particle + LinkCrowding + 1 - ReadCrowding] != 0) {
        velocity += own.Wanted.xyz;
        const Searcher searcher = MakeSearcher(particle, positionAndWeight, radius);
        const ivec3 firstCell = CellOf(positionAndWeight.xyz - searcher.Reach);
        const ivec3 lastCell = CellOf(positionAndWeight.xyz + searcher.Reach);
        for (int x = firstCell.x; x <= lastCell.x; ++x) {
            for (int y = firstCell.y; y <= lastCell.y; ++y) {
                for (int z = firstCell.z; z <= lastCell.z; ++z) {
                    const ivec3 cell = ivec3(x, y, z);
                    for (uint other = heads[SlotOf(cell)]; other != NoParticle; other = links[LinksPerParticle * other + LinkNext]) {
                        Touch touch;
                        if (FindTouch(searcher, other, cell, touch)) {
                            velocity -= touch.Share * dot(touch.Normal, own.Velocity.xyz - moved[other].Velocity.xyz) * touch.Normal;
                        }
                    }
                }
            }
        }
    }

    // The planes and the solids it touched after the particles pushed it: found again from there, as the first shader found
    // them, with the velocity of its free motion.
    vec3 position = positionAndWeight.xyz + own.Push.xyz;
    vec3 correction = own.Correction.xyz;
    TouchedColliders touched;
    PushOutOfColliders(position, correction, velocities[particle].xyz, radius, LeavingTravelOf(particle), touched);
    SetSpeedsAlongColliders(velocity, touched);

    velocities[particle].xyz = velocity;
}
