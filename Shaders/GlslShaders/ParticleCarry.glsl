#version 460 core
#include "Bindings.h"

// Moves some particles as a whole, with their velocities: turned around a point, and then moved. Not a motion: nothing is pushed,
// pulled or met on the way. See GpuParticleSolver::CarryParticles().

layout (local_size_x = 64) in;

// xyz: position. w: inverse mass, 0 for a fixed particle.
layout (std430, binding = ParticlePositionBinding) buffer Positions { vec4 positions[]; };
// xyz: velocity. w: radius.
layout (std430, binding = ParticleVelocityBinding) buffer Velocities { vec4 velocities[]; };

// As CarryConstants of GpuParticleSolver.cpp; the binding is PushConstantsBinding of Bindings.h. Vulkan will read the block as push constants.
// A number fits in the four bytes after a vec3 (std140).
layout (std140, binding = PushConstantsBinding) uniform PushConstants {
    vec3 Pivot;
    uint FirstParticle;
    vec3 Translation;
    uint ParticleCount;
    // A quaternion: x, y, z, w.
    vec4 Rotation;
};

vec3 Rotate(const vec4 rotation, const vec3 vector) {
    return vector + 2.0 * cross(rotation.xyz, cross(rotation.xyz, vector) + rotation.w * vector);
}

void main() {
    if (gl_GlobalInvocationID.x >= ParticleCount) {
        return;
    }
    const uint particle = FirstParticle + gl_GlobalInvocationID.x;
    positions[particle].xyz = Pivot + Rotate(Rotation, positions[particle].xyz - Pivot) + Translation;
    velocities[particle].xyz = Rotate(Rotation, velocities[particle].xyz);
}
