#version 460 core

// The ends of the debug lines of the particles that are in buffers of the GPU, found from the number of the vertex: two for each
// distance constraint, or six for each particle, the ends of a cross as large as its sphere. See ParticleLineDrawer.

// xyz: where each particle is after the last step of the physics, and where it was before it.
layout (std430, binding = 0) readonly buffer Positions { vec4 positions[]; };
layout (std430, binding = 1) readonly buffer PreviousPositions { vec4 previousPositions[]; };
// w: the radius of each particle, 0 for the ones that do not collide.
layout (std430, binding = 2) readonly buffer Radii { vec4 radii[]; };

struct DistanceConstraint {
    uint First;
    uint Second;
    float RestLength;
    float Compliance;
};

layout (std430, binding = 3) readonly buffer Constraints { DistanceConstraint constraints[]; };

// From the world to the screen.
uniform mat4 ViewProjection;
// Where the origin of the particles is, in the world.
uniform vec3 Origin;
// How far from where it was to where it is each particle is drawn.
uniform float Alpha;
// Whether the vertices are the ones of the crosses, or of the constraints.
uniform bool AreCrosses;

vec3 DrawnAt(const uint particle) {
    return mix(previousPositions[particle].xyz, positions[particle].xyz, Alpha) + Origin;
}

void main() {
    vec3 position;
    if (AreCrosses) {
        const uint particle = uint(gl_VertexID) / 6u;
        const uint end = uint(gl_VertexID) % 6u;
        // Along X, Y and Z: one end and then the other. A particle that does not collide has both in the same place, and no line.
        vec3 along = vec3(0.0);
        along[end / 2u] = (end & 1u) == 0u ? -1.0 : 1.0;
        position = DrawnAt(particle) + along * radii[particle].w;
    } else {
        const DistanceConstraint constraint = constraints[gl_VertexID / 2];
        position = DrawnAt((gl_VertexID & 1) == 0 ? constraint.First : constraint.Second);
    }
    gl_Position = ViewProjection * vec4(position, 1.0);
}
