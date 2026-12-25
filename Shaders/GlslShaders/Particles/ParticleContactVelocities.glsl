#version 460 core
#include "../Common/Bindings.h"
#include "../Common/ComputeGroups.h"

// The end of a substep when particles can touch: the contacts set the speeds along their normals, other particles then
// colliders, all at once. See Docs/Physics.md.

layout (local_size_x = GroupSize) in;

#include "ParticleStep.glsl"

#include "ParticleMoved.glsl"

// Before the contacts pushed them: where the contacts are found again. w: inverse mass.
layout (std430, binding = ParticlePositionBinding) readonly buffer Positions { vec4 positions[]; };
// xyz: velocity, of the free motion until written here. w: radius.
layout (std430, binding = ParticleVelocityBinding) buffer Velocities { vec4 velocities[]; };
layout (std430, binding = ParticleMovedBinding) readonly buffer MovedParticles { MovedParticle moved[]; };

// Not from velocities, which the others are writing.
#define RadiusOf(particle) moved[particle].Velocity.w

#include "ParticleColliders.glsl"
#include "ParticleCells.glsl"
#include "ParticlePairs.glsl"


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
    // Field by field: of the list, only the places that hold something are read.
    const vec4 ownVelocity = moved[particle].Velocity;
    const vec4 ownPush = moved[particle].Push;
    const float radius = ownVelocity.w;
    vec3 velocity = ownVelocity.xyz;

    // With the other particles: what each wanted, less what the two are doing.
    const uint touchedCount = uint(ownPush.w);
    if (touchedCount != 0) {
        velocity += moved[particle].Wanted.xyz;
        const Candidate candidate = ReadCandidate(particle, positionAndWeight, radius);
        if (touchedCount <= MaxListedTouches) {
            // The ones the first shader found, in the same order.
            for (uint index = 0; index < touchedCount; ++index) {
                const uint other = moved[particle].Touched[index];
                Touch touch;
                if (FindTouchOf(candidate, other, positions[other], touch)) {
                    velocity -= touch.Share * dot(touch.Normal, ownVelocity.xyz - moved[other].Velocity.xyz) * touch.Normal;
                }
            }
        } else {
            // More than are listed: looked for again, around it.
            const ivec3 firstCell = CellOf(positionAndWeight.xyz - candidate.SearchRadius);
            const ivec3 lastCell = CellOf(positionAndWeight.xyz + candidate.SearchRadius);
            for (int x = firstCell.x; x <= lastCell.x; ++x) {
                for (int y = firstCell.y; y <= lastCell.y; ++y) {
                    for (int z = firstCell.z; z <= lastCell.z; ++z) {
                        const ivec3 cell = ivec3(x, y, z);
                        for (uint other = heads[SlotOf(cell)]; other != NoParticle; other = contactData[ContactDataSize * other + NextInSlotOffset]) {
                            Touch touch;
                            if (FindTouch(candidate, other, cell, touch)) {
                                velocity -= touch.Share * dot(touch.Normal, ownVelocity.xyz - moved[other].Velocity.xyz) * touch.Normal;
                            }
                        }
                    }
                }
            }
        }
    }

    // The colliders: found again as the first shader did, with the velocity of the free motion.
    vec3 position = positionAndWeight.xyz + ownPush.xyz;
    vec3 correction = moved[particle].Correction.xyz;
    TouchedColliders touched;
    PushOutOfColliders(position, correction, velocities[particle].xyz, radius, FindMaxDepenetration(particle), touched);
    SetSpeedsAlongColliders(velocity, touched);

    velocities[particle].xyz = velocity;
}
