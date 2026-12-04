#version 460 core

// The contacts of a substep, for each particle, when particles can touch each other: the ones it overlaps push it away, then the
// planes and the solids push it out of them, and its velocity becomes what it really did. All the particles at once, each from where the
// others were before any was pushed: where they are put is written elsewhere. What the contacts between particles then do to the
// velocities is in ParticleContactVelocities.glsl, which runs after this. See GpuParticleSolver.

layout (local_size_x = 64) in;

// What this shader leaves of a particle to the one that runs after it.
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

// xyz: position. w: inverse mass, 0 for a fixed particle.
layout (std430, binding = 0) readonly buffer Positions { vec4 positions[]; };
// xyz: velocity. w: radius, 0 for a particle that does not collide.
layout (std430, binding = 1) readonly buffer Velocities { vec4 velocities[]; };
// xyz: how much the constraints moved the particle in this substep.
layout (std430, binding = 2) readonly buffer Corrections { vec4 corrections[]; };
layout (std430, binding = 3) writeonly buffer MovedParticles { MovedParticle moved[]; };
// As positions: where the particles are after the contacts.
layout (std430, binding = 4) writeonly buffer NewPositions { vec4 newPositions[]; };

#define RadiusOf(particle) velocities[particle].w

#include "ParticleColliders.glsl"
#include "ParticleCells.glsl"
#include "ParticlePairs.glsl"

uniform uint ParticleCount;
// How far leaving the overlaps with the other particles that were already there may take a particle, as a motion.
uniform float LeavingLimit;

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
    vec3 normals[MaxCrowdingTouches];
    float depths[MaxCrowdingTouches];
    vec3 push = vec3(0.0);
    vec3 wanted = vec3(0.0);
    // A fixed particle: nothing moves it, the ones that touch it find it.
    if (isFree && Searches(particle, radius)) {
        const Searcher searcher = MakeSearcher(particle, positionAndWeight, radius);
        // How far it went in this substep by its motion: its velocity, and what the constraints added to it.
        const vec3 motion = velocity * SubstepSeconds + correction;
        // Of what pushes it: the part that stops what the two came closer by in this substep, and the rest.
        vec3 stopped = vec3(0.0);
        vec3 leaving = vec3(0.0);
        vec3 slidBack = vec3(0.0);
        const ivec3 firstCell = CellOf(position - searcher.Reach);
        const ivec3 lastCell = CellOf(position + searcher.Reach);
        for (int x = firstCell.x; x <= lastCell.x; ++x) {
            for (int y = firstCell.y; y <= lastCell.y; ++y) {
                for (int z = firstCell.z; z <= lastCell.z; ++z) {
                    const ivec3 cell = ivec3(x, y, z);
                    for (uint other = heads[SlotOf(cell)]; other != NoParticle; other = links[LinksPerParticle * other + LinkNext]) {
                        Touch touch;
                        if (!FindTouch(searcher, other, cell, touch)) {
                            continue;
                        }
                        if (touchedCount < MaxCrowdingTouches) {
                            normals[touchedCount] = touch.Normal;
                            depths[touchedCount] = touch.Depth;
                        }
                        ++touchedCount;
                        // A distance constraint that only pushes.
                        const vec3 pushed = touch.Share * touch.Depth * touch.Normal;
                        push += pushed;
                        // The part of the overlap that they made in this substep, by coming closer, is stopped: a motion. The
                        // rest was already there.
                        const vec4 otherVelocity = velocities[other];
                        const vec3 otherMotion = otherVelocity.xyz * SubstepSeconds + corrections[other].xyz;
                        const float made = clamp(-dot(touch.Normal, motion - otherMotion) / touch.Depth, 0.0, 1.0);
                        stopped += made * pushed;
                        leaving += (1.0 - made) * pushed;
                        // What the two slid along each other in this substep is taken back, shared as the push is.
                        const vec3 slide = motion - otherMotion;
                        slidBack += touch.Share * SlideTakenBack(slide - dot(slide, touch.Normal) * touch.Normal, Friction * touch.Depth);
                        // Coming closer: they bounce back by the restitution. Already going apart: they go on as they were.
                        const float speedBefore = dot(touch.Normal, velocity - otherVelocity.xyz);
                        const float wantedSpeed = speedBefore < -RestingSpeed ? -Restitution * speedBefore : max(speedBefore, 0.0);
                        wanted += touch.Share * wantedSpeed * touch.Normal;
                    }
                }
            }
        }
        push -= slidBack;
        position += push;
        // Leaving the overlaps that were already there is a motion only for what is left of the pushes together, and up to a
        // limit. Together: what holds up a sphere of a pile is the little by which the push from below is more than the one
        // from above, however large the two are. A limit: what an impact leaves overlapping is taken apart, not thrown.
        const float leavingLength = length(leaving);
        correction += stopped + (leavingLength > LeavingLimit ? leaving * (LeavingLimit / leavingLength) : leaving) - slidBack;
    }
    links[LinksPerParticle * particle + LinkCrowding + 1 - ReadCrowding] = floatBitsToUint(FindCrowding(normals, depths, touchedCount));

    const vec3 correctionBeforeTheColliders = correction;
    if (isFree) {
        TouchedColliders touched;
        PushOutOfColliders(position, correction, velocity, radius, LeavingTravelOf(particle), touched);
        velocity += correction / SubstepSeconds;
    }
    newPositions[particle] = vec4(position, positionAndWeight.w);
    moved[particle] = MovedParticle(vec4(velocity, radius), vec4(push, 0.0), vec4(wanted, 0.0), vec4(correctionBeforeTheColliders, 0.0));
}
