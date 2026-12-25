#version 460 core
#include "ParticleVertices.glsl"
#include "RopeConstants.h"

// Moves the vertices of the tubes of the ropes around their particles, as VE::ParticleSurfaces::MoveVertices() does on the CPU. An
// invocation for each side of the tube (x) of each rope (y): it goes along the whole rope, because where a ring begins comes from the
// ring before it.

layout (local_size_x = GroupSize) in;

const float HalfPi = 1.5707963267948966;

// As TransportNormal() of ParticleSurfaces.cpp: parallel transport along the rope, by projection.
vec3 TransportNormal(const vec3 normal, const vec3 tangent) {
    const vec3 transported = normal - tangent * dot(normal, tangent);
    const float transportedLength = length(transported);
    if (transportedLength > 1e-3) {
        return transported / transportedLength;
    }
    const vec3 axis = abs(tangent.y) < 0.9 ? vec3(0.0, 1.0, 0.0) : vec3(0.0, 0.0, 1.0);
    return normalize(axis - tangent * dot(axis, tangent));
}

// The vertex of a ring on the side of the invocation. tilt: 0 around the rope, towards its ends as far as their tips.
void WriteRingVertex(const uint rope, const uint ring, const uint side, const vec3 center, const vec3 outwards, const vec3 tangent, const float tilt) {
    const vec3 normal = outwards * cos(tilt) + tangent * sin(tilt);
    WriteVertex(rope, ring * (Sides + 1u) + side, center + normal * objects[rope].Radius, normal);
}

void main() {
    const uint rope = FirstObject + gl_GlobalInvocationID.y;
    const uint side = gl_GlobalInvocationID.x;
    if (side > Sides) {
        return;
    }
    // The last vertex of a ring is the first one again.
    const float angle = 4.0 * HalfPi * float(side % Sides) / float(Sides);
    const uint last = objects[rope].ParticleCount - 1u;

    vec3 tangent = vec3(1.0, 0.0, 0.0);
    vec3 normal = vec3(0.0);
    for (uint particle = 0u; particle <= last; ++particle) {
        const vec3 along = FindDrawn(rope, min(particle + 1u, last)) - FindDrawn(rope, max(particle, 1u) - 1u);
        const float alongLength = length(along);
        // Folded onto itself there: it goes on as before.
        tangent = alongLength > 0.0 ? along / alongLength : tangent;
        normal = TransportNormal(normal, tangent);

        const vec3 center = FindDrawn(rope, particle);
        const vec3 outwards = normal * cos(angle) + cross(tangent, normal) * sin(angle);
        for (uint ring = 0u; particle == 0u && ring < EndRings; ++ring) {
            WriteRingVertex(rope, ring, side, center, outwards, tangent, -HalfPi * float(EndRings - ring) / float(EndRings));
        }
        WriteRingVertex(rope, EndRings + particle, side, center, outwards, tangent, 0.0);
        for (uint ring = 1u; particle == last && ring <= EndRings; ++ring) {
            WriteRingVertex(rope, EndRings + last + ring, side, center, outwards, tangent, HalfPi * float(ring) / float(EndRings));
        }
    }
}
