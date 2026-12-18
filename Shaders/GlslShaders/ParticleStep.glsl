// The values of a step that the particle shaders share, sent once in a step: GpuParticleSolver::StepUniforms, in the same order.
// Include it once, before the other Particle*.glsl files.

#include "Bindings.h"

layout (std140, binding = StepBinding) uniform Step {
    vec3 Gravity;
    float SubstepSeconds;
    uint ParticleCount;
    // Of the fixed particles that are moved in this step.
    uint MoveCount;
    uint PlaneCount;
    uint SolidCount;
    float InverseSubstepSquared;
    // How far leaving an old overlap with a collider may take a particle in a substep.
    float Allowance;
    // Slower impacts do not bounce.
    float RestingSpeed;
    float Restitution;
    // Of the push of a contact.
    float Friction;
    // How far leaving the old overlaps with other particles may take a particle in a substep.
    float LeavingLimit;
    // At least the largest distance at which two particles touch.
    float InverseCellSize;
    // The slots are a power of two: this is one less.
    uint SlotMask;
    // How far from a particle the center of one that touches it can be, beyond its own radius.
    float LargestRadius;
    float InverseRegionSize;
    float StepSeconds;
    // What the gravity adds in the step.
    float StepSlack;
};

// Closer than this, two particles have no direction to be pushed apart along: VE::Particle::SamePlaceDistance.
const float SamePlaceDistance = 1e-9;
