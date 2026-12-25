// Whether two particles touch, and how a contact is shared, for ParticleContacts.glsl and ParticleContactVelocities.glsl, which
// include it after ParticleCells.glsl and declare positions (xyz, inverse mass) and RadiusOf(particle).

#include "../Common/Bindings.h"
#include "GpuParticleConstants.h"
#include "ParticleConstants.h"

// As ContactConstants of GpuContacts.cpp; the block is the push constants of the pipeline.
layout (std140, push_constant) uniform PushConstants {
    // Which of the two averaging divisors of each particle is of the substep before.
    uint ReadDivisor;
};

// A contact of a particle with another one.
struct Touch {
    // From the other particle to this one.
    vec3 Normal;
    // How much they overlap.
    float Depth;
    // The share that moves this particle: by inverse masses, and averaged with its other contacts.
    float Share;
};

// Beyond these, a contact counts as if it pushed along every other.
const uint MaxAveragedTouches = 16;

// With several contacts the divisor is half as much again, so that a column settles. See Docs/Physics.md.
const float SeveralTouchesFactor = 1.5;

// Constraint averaging: how many times too far the contacts push a particle together, so that each pushes by 1 / this. Macklin 2014 eq. 13,
// shared by the two particles and weighed by depth. See Docs/Physics.md.
// normals, depths: of its first contacts. touchedCount: how many it has.
float FindAveragingDivisor(const vec3 normals[MaxAveragedTouches], const float depths[MaxAveragedTouches], const uint touchedCount) {
    const uint kept = min(touchedCount, MaxAveragedTouches);
    if (kept == 0) {
        return 0.0;
    }
    uint deepest = 0;
    for (uint contact = 1; contact < kept; ++contact) {
        deepest = depths[contact] > depths[deepest] ? contact : deepest;
    }
    float divisor = 0.0;
    for (uint contact = 0; contact < kept; ++contact) {
        divisor += depths[contact] / depths[deepest] * max(dot(normals[contact], normals[deepest]), 0.0);
    }
    // The ones beyond the first, as if each was as deep and pushed the same way.
    return (touchedCount > 1 ? SeveralTouchesFactor : 1.0) * (divisor + float(touchedCount - kept));
}

// A particle that looks for the ones it touches.
struct Candidate {
    uint Particle;
    // xyz: where it is. w: its inverse mass, which is not 0.
    vec4 PositionAndWeight;
    float Radius;
    // 0: none.
    uint Group;
    // Of its contacts in the substep before.
    float AveragingDivisor;
    // See SelfDistanceOffset.
    float SelfDistance;
    // See RestPositionOffset.
    vec3 Rest;
    // How far from it the center of a particle that it touches can be.
    float SearchRadius;
};

vec3 RestOf(const uint particle) {
    const uint first = ContactDataSize * particle + RestPositionOffset;
    return vec3(uintBitsToFloat(contactData[first]), uintBitsToFloat(contactData[first + 1]), uintBitsToFloat(contactData[first + 2]));
}

Candidate ReadCandidate(const uint particle, const vec4 positionAndWeight, const float radius) {
    const uint first = ContactDataSize * particle;
    Candidate candidate;
    candidate.Particle = particle;
    candidate.PositionAndWeight = positionAndWeight;
    candidate.Radius = radius;
    candidate.Group = contactData[first + GroupOffset] & GroupMask;
    candidate.AveragingDivisor = uintBitsToFloat(contactData[first + AveragingDivisorOffset + ReadDivisor]);
    candidate.SelfDistance = uintBitsToFloat(contactData[first + SelfDistanceOffset]);
    candidate.Rest = RestOf(particle);
    candidate.SearchRadius = max(radius + LargestRadius, candidate.SelfDistance);
    return candidate;
}

// Whether a particle touches another one.
bool FindTouchOf(const Candidate candidate, const uint other, const vec4 otherPositionAndWeight, out Touch touch) {
    float minimum;
    if (candidate.Group != 0 && (contactData[ContactDataSize * other + GroupOffset] & GroupMask) == candidate.Group) {
        // Two of the same object: only if it is kept out of itself, and they are not next to each other at rest.
        minimum = distance(candidate.Rest, RestOf(other)) > candidate.SelfDistance * NextToEachOther ? candidate.SelfDistance : 0.0;
    } else {
        const float otherRadius = RadiusOf(other);
        // What is in the grid only to be kept out of its own object does not touch the others.
        minimum = candidate.Radius > 0.0 && otherRadius > 0.0 ? candidate.Radius + otherRadius : 0.0;
    }
    const vec3 difference = candidate.PositionAndWeight.xyz - otherPositionAndWeight.xyz;
    const float distanceBetween = length(difference);
    if (distanceBetween >= minimum) {
        return false;
    }
    // In the same place: apart along any direction, up. Opposite for the two.
    touch.Normal = distanceBetween < SamePlaceDistance ? vec3(0.0, candidate.Particle > other ? 1.0 : -1.0, 0.0) : difference / distanceBetween;
    touch.Depth = minimum - distanceBetween;
    // The larger divisor of the substep before, the same for the two: what one gets the other gives.
    const float sharedDivisor = max(max(candidate.AveragingDivisor, uintBitsToFloat(contactData[ContactDataSize * other + AveragingDivisorOffset + ReadDivisor])), 1.0);
    touch.Share = candidate.PositionAndWeight.w / (candidate.PositionAndWeight.w + otherPositionAndWeight.w) / sharedDivisor;
    return true;
}

// Whether a particle touches another one, found in the list of the slot of cell.
bool FindTouch(const Candidate candidate, const uint other, const ivec3 cell, out Touch touch) {
    if (other == candidate.Particle) {
        return false;
    }
    const vec4 otherPositionAndWeight = positions[other];
    // Several cells share a slot: only the particles of this cell, so that each is found once.
    if (CellOf(otherPositionAndWeight.xyz) != cell) {
        return false;
    }
    return FindTouchOf(candidate, other, otherPositionAndWeight, touch);
}
