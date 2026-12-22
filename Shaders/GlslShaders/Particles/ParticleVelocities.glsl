#version 460 core
#include "../Common/Bindings.h"
#include "../Common/ComputeGroups.h"

// The end of a substep when no particles can touch: the colliders push each particle out, its velocity becomes what it did,
// and the colliders set its speed along their normals.

layout (local_size_x = GroupSize) in;

#include "ParticleStep.glsl"

// xyz: position. w: inverse mass, 0 for a fixed particle.
layout (std430, binding = ParticlePositionBinding) buffer Positions { vec4 positions[]; };
// xyz: velocity. w: radius, 0 for a particle that does not collide.
layout (std430, binding = ParticleVelocityBinding) buffer Velocities { vec4 velocities[]; };
// xyz: how much the constraints moved the particle in this substep.
layout (std430, binding = ParticleCorrectionBinding) readonly buffer Corrections { vec4 corrections[]; };

#include "ParticleColliders.glsl"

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
    const vec4 velocityAndRadius = velocities[particle];
    vec3 position = positionAndWeight.xyz;
    vec3 velocity = velocityAndRadius.xyz;
    vec3 correction = corrections[particle].xyz;

    TouchedColliders touched;
    // No particle here is of an object that is kept out of itself: out of an overlap that was there, all the way.
    PushOutOfColliders(position, correction, velocity, velocityAndRadius.w, 1e30, touched);
    velocity += correction / SubstepSeconds;
    SetSpeedsAlongColliders(velocity, touched);

    positions[particle].xyz = position;
    velocities[particle].xyz = velocity;
}
