#version 460 core
#include "Bindings.h"

// The ends of the debug lines of the particles that are in buffers of the GPU, found from the number of the vertex: two for each
// distance constraint, or six for each particle, the ends of a cross as large as its sphere. See ParticleLineDrawer.

// xyz: where each particle is after the last step of the physics, and where it was before it.
layout (std430, binding = ParticleLinePositionBinding) readonly buffer Positions { vec4 positions[]; };
layout (std430, binding = ParticleLinePreviousPositionBinding) readonly buffer PreviousPositions { vec4 previousPositions[]; };
// w: the radius of each particle, 0 for the ones that do not collide.
layout (std430, binding = ParticleLineRadiusBinding) readonly buffer Radii { vec4 radii[]; };

struct DistanceConstraint {
    uint First;
    uint Second;
    float RestLength;
    float Compliance;
};

layout (std430, binding = ParticleLineConstraintBinding) readonly buffer Constraints { DistanceConstraint constraints[]; };

#include "ParticleLineConstants.glsl"

vec3 DrawnAt(const uint particle) {
    return mix(previousPositions[particle].xyz, positions[particle].xyz, Alpha) + Origin;
}

void main() {
    vec3 position;
    if (AreCrosses != 0u) {
        const uint particle = uint(gl_VertexIndex) / 6u;
        const uint end = uint(gl_VertexIndex) % 6u;
        // Along X, Y and Z: one end and then the other. A particle that does not collide has both in the same place, and no line.
        vec3 along = vec3(0.0);
        along[end / 2u] = (end & 1u) == 0u ? -1.0 : 1.0;
        position = DrawnAt(particle) + along * radii[particle].w;
    } else {
        const DistanceConstraint constraint = constraints[gl_VertexIndex / 2];
        position = DrawnAt((gl_VertexIndex & 1) == 0 ? constraint.First : constraint.Second);
    }
    gl_Position = ViewProjection * vec4(position, 1.0);
}
