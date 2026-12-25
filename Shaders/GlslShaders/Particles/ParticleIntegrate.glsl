#version 460 core
#include "../Common/Bindings.h"
#include "../Common/ComputeGroups.h"

// The first part of a substep: the particles move freely, with their velocity and the gravity. See GpuParticleSolver.

layout (local_size_x = GroupSize) in;

#include "ParticleStep.glsl"

// xyz: position. w: inverse mass, 0 for a fixed particle.
layout (std430, binding = ParticlePositionBinding) buffer Positions { vec4 positions[]; };
// xyz: velocity. w: radius.
layout (std430, binding = ParticleVelocityBinding) buffer Velocities { vec4 velocities[]; };
// xyz: how much the constraints moved the particle in this substep.
layout (std430, binding = ParticleCorrectionBinding) writeonly buffer Corrections { vec4 corrections[]; };

#include "ParticleCells.glsl"

void main() {
    const uint particle = gl_GlobalInvocationID.x;
    if (particle >= ParticleCount) {
        return;
    }
    corrections[particle] = vec4(0.0);
    const vec4 position = positions[particle];
    if (position.w > 0.0) {
        vec3 velocity = velocities[particle].xyz + Gravity * SubstepSeconds;
        const float selfDistance = uintBitsToFloat(contactData[ContactDataSize * particle + SelfDistanceOffset]);
        if (selfDistance > 0.0) {
            const float limit = SelfTravelShare * selfDistance / SubstepSeconds;
            const float speed = length(velocity);
            if (speed > limit) {
                velocity *= limit / speed;
            }
        }
        velocities[particle].xyz = velocity;
        positions[particle].xyz = position.xyz + velocity * SubstepSeconds;
    }
}
