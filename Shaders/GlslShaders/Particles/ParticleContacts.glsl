#version 460 core
#include "../Common/Bindings.h"
#include "../Common/ComputeGroups.h"

// The contacts of a substep for each particle, all at once: other particles, then the colliders, then the velocity. Writes
// the positions elsewhere. ParticleContactVelocities.glsl runs after it. See Docs/Physics.md.

layout (local_size_x = GroupSize) in;

#include "ParticleStep.glsl"

#include "ParticleMoved.glsl"

// xyz: position. w: inverse mass, 0 for a fixed particle.
layout (std430, binding = ParticlePositionBinding) readonly buffer Positions { vec4 positions[]; };
// xyz: velocity. w: radius, 0 for a particle that does not collide.
layout (std430, binding = ParticleVelocityBinding) readonly buffer Velocities { vec4 velocities[]; };
// xyz: how much the constraints moved the particle in this substep.
layout (std430, binding = ParticleCorrectionBinding) readonly buffer Corrections { vec4 corrections[]; };
layout (std430, binding = ParticleMovedBinding) writeonly buffer MovedParticles { MovedParticle moved[]; };
// As positions: where the particles are after the contacts.
layout (std430, binding = ParticleContactPositionBinding) writeonly buffer NewPositions { vec4 newPositions[]; };

#define RadiusOf(particle) velocities[particle].w

#include "ParticleColliders.glsl"
#include "ParticleCells.glsl"
#include "ParticlePairs.glsl"


void main() {
    const uint particle = gl_GlobalInvocationID.x;
    if (particle >= ParticleCount) {
        return;
    }
    const vec4 positionAndWeight = positions[particle];
    const vec4 velocityAndRadius = velocities[particle];
    const float radius = velocityAndRadius.w;
    const bool isFree = positionAndWeight.w > 0.0;
    vec3 position = positionAndWeight.xyz;
    vec3 velocity = velocityAndRadius.xyz;
    vec3 correction = corrections[particle].xyz;

    uint touchedCount = 0;
    vec3 normals[MaxAveragedTouches];
    float depths[MaxAveragedTouches];
    vec3 push = vec3(0.0);
    vec3 wanted = vec3(0.0);
    // A fixed particle: nothing moves it, the ones that touch it find it.
    if (isFree && IsCandidate(particle, radius)) {
        const Candidate candidate = ReadCandidate(particle, positionAndWeight, radius);
        // How far it went in this substep by its motion: its velocity, and what the constraints added to it.
        const vec3 motion = velocity * SubstepSeconds + correction;
        // Of what pushes it: the part that stops the approach of this substep, and the rest.
        vec3 stopped = vec3(0.0);
        vec3 leaving = vec3(0.0);
        vec3 slidBack = vec3(0.0);
        const ivec3 firstCell = CellOf(position - candidate.SearchRadius);
        const ivec3 lastCell = CellOf(position + candidate.SearchRadius);
        for (int x = firstCell.x; x <= lastCell.x; ++x) {
            for (int y = firstCell.y; y <= lastCell.y; ++y) {
                for (int z = firstCell.z; z <= lastCell.z; ++z) {
                    const ivec3 cell = ivec3(x, y, z);
                    for (uint other = heads[SlotOf(cell)]; other != NoParticle; other = contactData[ContactDataSize * other + NextInSlotOffset]) {
                        Touch touch;
                        if (!FindTouch(candidate, other, cell, touch)) {
                            continue;
                        }
                        if (touchedCount < MaxAveragedTouches) {
                            normals[touchedCount] = touch.Normal;
                            depths[touchedCount] = touch.Depth;
                        }
                        if (touchedCount < MaxListedTouches) {
                            moved[particle].Touched[touchedCount] = other;
                        }
                        ++touchedCount;
                        // A distance constraint that only pushes.
                        const vec3 pushed = touch.Share * touch.Depth * touch.Normal;
                        push += pushed;
                        // The overlap made in this substep is stopped. The rest was already there.
                        const vec4 otherVelocity = velocities[other];
                        const vec3 otherMotion = otherVelocity.xyz * SubstepSeconds + corrections[other].xyz;
                        const float made = clamp(-dot(touch.Normal, motion - otherMotion) / touch.Depth, 0.0, 1.0);
                        stopped += made * pushed;
                        leaving += (1.0 - made) * pushed;
                        // Friction, shared as the push is.
                        const vec3 slide = motion - otherMotion;
                        slidBack += touch.Share * SlideTakenBack(slide - dot(slide, touch.Normal) * touch.Normal, Friction * touch.Depth);
                        // Coming closer: bounce by the restitution. Going apart: unchanged.
                        const float speedBefore = dot(touch.Normal, velocity - otherVelocity.xyz);
                        const float wantedSpeed = speedBefore < -RestitutionThreshold ? -Restitution * speedBefore : max(speedBefore, 0.0);
                        wanted += touch.Share * wantedSpeed * touch.Normal;
                    }
                }
            }
        }
        push -= slidBack;
        position += push;
        // Leaving the old overlaps: together, and up to a limit. See Docs/Physics.md.
        const float leavingLength = length(leaving);
        correction += stopped + (leavingLength > MaxPairDepenetrationMotion ? leaving * (MaxPairDepenetrationMotion / leavingLength) : leaving) - slidBack;
    }
    contactData[ContactDataSize * particle + AveragingDivisorOffset + 1 - ReadDivisor] = floatBitsToUint(FindAveragingDivisor(normals, depths, touchedCount));

    const vec3 correctionBeforeTheColliders = correction;
    if (isFree) {
        TouchedColliders touched;
        PushOutOfColliders(position, correction, velocity, radius, FindMaxDepenetration(particle), touched);
        velocity += correction / SubstepSeconds;
    }
    newPositions[particle] = vec4(position, positionAndWeight.w);
    // Field by field: the empty places of the list are not written.
    moved[particle].Velocity = vec4(velocity, radius);
    moved[particle].Push = vec4(push, float(touchedCount));
    moved[particle].Wanted = vec4(wanted, 0.0);
    moved[particle].Correction = vec4(correctionBeforeTheColliders, 0.0);
}
