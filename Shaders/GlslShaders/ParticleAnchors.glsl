#version 460 core

// Puts the fixed particles that are being moved a part of their way, in a substep: what they hold is pulled as by a real motion.
// See GpuParticleSolver.

layout (local_size_x = 64) in;

#include "ParticleStep.glsl"

struct FixedMove {
    vec3 Start;
    uint Particle;
    vec3 Target;
    float Padding;
};

// xyz: position. w: inverse mass, 0 for a fixed particle.
layout (std430, binding = 0) buffer Positions { vec4 positions[]; };
layout (std430, binding = 4) readonly buffer FixedMoves { FixedMove moves[]; };

// As AnchorConstants of GpuParticleSolver.cpp; the binding is VE::PushConstants::Binding. Vulkan will read the block as push constants.
layout (std140, binding = 3) uniform PushConstants {
    // 0: where they were when the step began. 1: where they are when it ends.
    float Progress;
};

void main() {
    const uint index = gl_GlobalInvocationID.x;
    if (index >= MoveCount) {
        return;
    }
    const FixedMove move = moves[index];
    positions[move.Particle].xyz = mix(move.Start, move.Target, Progress);
}
