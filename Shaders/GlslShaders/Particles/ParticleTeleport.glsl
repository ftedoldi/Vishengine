#version 460 core
#include "../Common/Bindings.h"
#include "../Common/ComputeGroups.h"

// Moves some particles as a whole, with their velocities: turned around a point, and then moved. Not a motion: nothing is pushed,
// pulled or met on the way. See GpuParticleSolver::TeleportParticles().

layout (local_size_x = GroupSize) in;

// xyz: position. w: inverse mass, 0 for a fixed particle.
layout (std430, binding = ParticlePositionBinding) buffer Positions { vec4 positions[]; };
// xyz: velocity. w: radius.
layout (std430, binding = ParticleVelocityBinding) buffer Velocities { vec4 velocities[]; };

// As TeleportConstants of GpuParticleSolver.cpp; the block is the push constants of the pipeline.
// A number fits in the four bytes after a vec3 (std140).
layout (std140, push_constant) uniform PushConstants {
    vec3 Pivot;
    uint FirstParticle;
    vec3 Translation;
    uint ParticleCount;
    // A quaternion: x, y, z, w.
    vec4 Rotation;
};

#include "../Common/Quaternion.glsl"

void main() {
    if (gl_GlobalInvocationID.x >= ParticleCount) {
        return;
    }
    const uint particle = FirstParticle + gl_GlobalInvocationID.x;
    positions[particle].xyz = Pivot + Rotate(Rotation, positions[particle].xyz - Pivot) + Translation;
    velocities[particle].xyz = Rotate(Rotation, velocities[particle].xyz);
}
