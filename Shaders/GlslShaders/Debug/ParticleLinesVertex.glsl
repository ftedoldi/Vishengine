#version 460 core
#include "../Common/Bindings.h"

// The ends of the debug lines of the particles that are in buffers of the GPU, found from the number of the vertex: two for each
// distance constraint, or six for each particle, the ends of a cross as large as its sphere. See ParticleLineDrawer.

// xyz: where each particle is after the last step of the physics, and where it was before it.
layout (std430, binding = ParticleLinePositionBinding) readonly buffer Positions { vec4 positions[]; };
layout (std430, binding = ParticleLinePreviousPositionBinding) readonly buffer PreviousPositions { vec4 previousPositions[]; };
// w: the radius of each particle, 0 for the ones that do not collide.
layout (std430, binding = ParticleLineRadiusBinding) readonly buffer Radii { vec4 radii[]; };

#include "../Particles/DistanceConstraint.glsl"

layout (std430, binding = ParticleLineConstraintBinding) readonly buffer Constraints { DistanceConstraint constraints[]; };

// As ParticleLineConstants of ParticleLineDrawer.cpp: a number takes the four bytes after a vec3 (std140).
layout (std140, push_constant) uniform PushConstants {
    // From the world to the screen.
    mat4 ViewProjection;
    // Where the origin of the particles is, in the world.
    vec3 Origin;
    // How far from where it was to where it is each particle is drawn.
    float Alpha;
    vec3 Color;
    // 1 for the vertices of the crosses, 0 for the ones of the constraints. A bool has no layout in a block for Vulkan.
    uint AreCrosses;
};

layout (location = 0) flat out vec3 LineColor;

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
    LineColor = Color;
    gl_Position = ViewProjection * vec4(position, 1.0);
}
