#version 460 core

// Moves some particles as a whole, with their velocities: turned around a point, and then moved. Not a motion: nothing is pushed,
// pulled or met on the way. See GpuParticleSolver::CarryParticles().

layout (local_size_x = 64) in;

// xyz: position. w: inverse mass, 0 for a fixed particle.
layout (std430, binding = 0) buffer Positions { vec4 positions[]; };
// xyz: velocity. w: radius.
layout (std430, binding = 1) buffer Velocities { vec4 velocities[]; };

uniform uint FirstParticle;
uniform uint ParticleCount;
uniform vec3 Pivot;
// A quaternion: x, y, z, w.
uniform vec4 Rotation;
uniform vec3 Translation;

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
