#version 460 core
#include "Bindings.h"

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
layout (std430, binding = ParticlePositionBinding) buffer Positions { vec4 positions[]; };
layout (std430, binding = ParticleFixedMoveBinding) readonly buffer FixedMoves { FixedMove moves[]; };

// As AnchorConstants of GpuParticleSolver.cpp; the binding is PushConstantsBinding of Bindings.h. Vulkan will read the block as push constants.
layout (std140, binding = PushConstantsBinding) uniform PushConstants {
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
