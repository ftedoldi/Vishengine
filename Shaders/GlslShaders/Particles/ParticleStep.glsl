// The values of a step that the particle shaders share, sent once in a step: GpuStepUniforms, in the same order.
// Include it once, before the other Particle*.glsl files.

#include "../Common/Bindings.h"

layout (std140, binding = StepBinding) uniform Step {
    vec3 Gravity;
    float SubstepSeconds;
    uint ParticleCount;
    // Of the fixed particles that are moved in this step.
    uint MoveCount;
    uint PlaneCount;
    uint SolidCount;
    float InverseSubstepSquared;
    // The most that the depenetration from a collider may add to the motion of a particle in a substep.
    float MaxDepenetrationMotion;
    // Slower impacts do not bounce.
    float RestitutionThreshold;
    float Restitution;
    // Of the push of a contact.
    float Friction;
    // The same, from other particles.
    float MaxPairDepenetrationMotion;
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
