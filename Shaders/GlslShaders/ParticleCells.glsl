// The grid of the colliding particles, for the contact shaders: hashed cubic cells, a linked list for each slot. See
// Docs/Physics.md.

// Eight numbers for each particle, at LinksPerParticle * particle + these.
const uint LinksPerParticle = 8;
// Its group in GroupMask (0: collides with everything), and SearchesBit when it has something else to touch in this step.
const uint LinkGroup = 0;
const uint GroupMask = 0x7FFFFFFFu;
const uint SearchesBit = 0x80000000u;
// The next particle of its slot, or NoParticle.
const uint LinkNext = 1;
// Its crowding (ParticlePairs.glsl) as float bits, of the last two substeps. 0: it touched none.
const uint LinkCrowding = 2;
// Its rest position, as the bits of three floats.
const uint LinkRest = 4;
// Its SelfDistance, as the bits of a float.
const uint LinkSelfDistance = 7;

// VE::Particle::SelfTravelShare.
const float SelfTravelShare = 0.2;

layout (std430, binding = 6) buffer Links { uint links[]; };
// The first particle of each slot, or NoParticle.
layout (std430, binding = 7) buffer Heads { uint heads[]; };

const uint NoParticle = 0xFFFFFFFFu;

// At least the largest distance at which two particles touch.
uniform float InverseCellSize;
// The slots are a power of two: this is one less.
uniform uint SlotMask;

// Whether a particle is in the grid: it collides, and has something to touch. radius: its own.
bool Searches(const uint particle, const float radius) {
    const uint groupAndBit = links[LinksPerParticle * particle + LinkGroup];
    const bool collides = radius > 0.0 || links[LinksPerParticle * particle + LinkSelfDistance] != 0u;
    return collides && (groupAndBit == 0u || (groupAndBit & SearchesBit) != 0u);
}

// How far a particle is taken out of an old overlap with a collider in a substep: all of it, but a self object less.
float LeavingTravelOf(const uint particle) {
    const float selfDistance = uintBitsToFloat(links[LinksPerParticle * particle + LinkSelfDistance]);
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
