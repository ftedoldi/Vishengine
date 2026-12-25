// The grid of the colliding particles, for the contact shaders: hashed cubic cells, a linked list for each slot. See
// Docs/Physics.md.

#include "../Common/Bindings.h"
#include "GpuParticleConstants.h"
#include "ParticleConstants.h"

// Of a particle: at ContactDataSize * particle + one of the places of GpuParticleConstants.h.
layout (std430, binding = ParticleContactDataBinding) buffer ContactData { uint contactData[]; };
// The first particle of each slot, or NoParticle.
layout (std430, binding = ParticleHeadBinding) buffer Heads { uint heads[]; };

// Whether a particle is in the grid: it collides, and has something to touch. radius: its own.
bool IsCandidate(const uint particle, const float radius) {
    const uint groupAndBit = contactData[ContactDataSize * particle + GroupOffset];
    const bool collides = radius > 0.0 || contactData[ContactDataSize * particle + SelfDistanceOffset] != 0u;
    return collides && (groupAndBit == 0u || (groupAndBit & CandidateBit) != 0u);
}

// How far a particle is taken out of an old overlap with a collider in a substep: all of it, but a self object less.
float FindMaxDepenetration(const uint particle) {
    const float selfDistance = uintBitsToFloat(contactData[ContactDataSize * particle + SelfDistanceOffset]);
    return selfDistance > 0.0 ? SelfTravelShare * selfDistance : 1e30;
}

ivec3 CellOf(const vec3 position) {
    return ivec3(floor(position * InverseCellSize));
}

uint SlotOf(const ivec3 cell) {
    // Large primes, multiplied as unsigned numbers, which wrap around instead of overflowing.
    const uvec3 hashed = uvec3(cell) * uvec3(92837111u, 689287499u, 283923481u);
    uint hash = hashed.x ^ hashed.y ^ hashed.z;
    // Mix the high bits of the cell into the low ones, which are the slot.
    hash ^= hash >> 16;
    hash *= 0x85EBCA6Bu;
    hash ^= hash >> 13;
    hash *= 0xC2B2AE35u;
    hash ^= hash >> 16;
    return hash & SlotMask;
}
