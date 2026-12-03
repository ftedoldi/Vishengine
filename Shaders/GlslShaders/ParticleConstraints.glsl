#version 460 core

// Solves the distance constraints of one color, all at once: no two of them move the same particle, so none reads what another
// writes. Each moves its particles once, as much as it needs to be satisfied, weighed by their masses and its compliance (XPBD).
// See GpuParticleSolver and ColoredConstraints.

layout (local_size_x = 64) in;

struct DistanceConstraint {
    uint First;
    uint Second;
    float RestLength;
    float Compliance;
};

// xyz: position. w: inverse mass, 0 for a fixed particle.
layout (std430, binding = 0) buffer Positions { vec4 positions[]; };
// xyz: how much the constraints moved the particle in this substep.
layout (std430, binding = 2) buffer Corrections { vec4 corrections[]; };
// Sorted by color.
layout (std430, binding = 3) readonly buffer Constraints { DistanceConstraint constraints[]; };

// The constraints of the color: where they begin, and how many they are.
uniform uint FirstConstraint;
uniform uint ConstraintCount;
// The compliance is in units of the substep: the shorter the substep, the stiffer a soft constraint must push to stay as soft.
uniform float InverseSubstepSquared;
// Two particles closer than this are in the same place: there is no direction to push them along.
uniform float SamePlaceDistance;

void main() {
    if (gl_GlobalInvocationID.x >= ConstraintCount) {
        return;
    }
    const DistanceConstraint constraint = constraints[FirstConstraint + gl_GlobalInvocationID.x];
    const vec4 first = positions[constraint.First];
    const vec4 second = positions[constraint.Second];
    const vec3 difference = first.xyz - second.xyz;
    const float distanceBetween = length(difference);
    if (distanceBetween < SamePlaceDistance) {
        return;
    }
    const vec3 direction = difference / distanceBetween;
    const float deltaLambda = -(distanceBetween - constraint.RestLength) / (first.w + second.w + constraint.Compliance * InverseSubstepSquared);
    // A fixed particle is not written: any number of constraints of a color hold onto it, and they would write it together.
    if (first.w > 0.0) {
        const vec3 correction = first.w * deltaLambda * direction;
        positions[constraint.First].xyz = first.xyz + correction;
        corrections[constraint.First].xyz += correction;
    }
    if (second.w > 0.0) {
        const vec3 correction = -second.w * deltaLambda * direction;
        positions[constraint.Second].xyz = second.xyz + correction;
        corrections[constraint.Second].xyz += correction;
    }
}
