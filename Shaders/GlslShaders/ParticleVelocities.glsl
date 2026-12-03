#version 460 core

// The last part of a substep when no particle can touch another, for each particle: the planes push it back above them, its
// velocity becomes what it really did (the free motion, plus what the constraints and the planes added to it), and the planes it
// touched set its speed along their normals. See GpuParticleSolver.

layout (local_size_x = 64) in;

// xyz: position. w: inverse mass, 0 for a fixed particle.
layout (std430, binding = 0) buffer Positions { vec4 positions[]; };
// xyz: velocity. w: radius, 0 for a particle that does not collide.
layout (std430, binding = 1) buffer Velocities { vec4 velocities[]; };
// xyz: how much the constraints moved the particle in this substep.
layout (std430, binding = 2) readonly buffer Corrections { vec4 corrections[]; };

#include "ParticlePlanes.glsl"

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
    const vec4 velocityAndRadius = velocities[particle];
    vec3 position = positionAndWeight.xyz;
    vec3 velocity = velocityAndRadius.xyz;
    vec3 correction = corrections[particle].xyz;

    TouchedPlanes touched;
    PushOutOfPlanes(position, correction, velocity, velocityAndRadius.w, touched);
    velocity += correction / SubstepSeconds;
    SetSpeedsAlongPlanes(velocity, touched);

    positions[particle].xyz = position;
    velocities[particle].xyz = velocity;
}
