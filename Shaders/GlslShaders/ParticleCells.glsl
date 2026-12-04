// The grid in which the particles that collide are looked for, for the shaders of the contacts between particles, which include
// this file. Space is divided into cubic cells, and each cell is hashed into a slot of a table, as in SpatialHash: the grid has no
// bounds. The particles of a slot are a list: the table has the first, and each particle has the next. Two cells may share a slot.
// See GpuParticleSolver.

// Eight numbers for each particle, at LinksPerParticle * particle + these.
const uint LinksPerParticle = 8;
// Its group, in the bits of GroupMask: the particles of a group do not collide with each other; 0 is no group, they collide with
// everything. And SearchesBit, for a particle of a group that has something else to touch in this step: see ParticleRegions.glsl.
const uint LinkGroup = 0;
const uint GroupMask = 0x7FFFFFFFu;
const uint SearchesBit = 0x80000000u;
// The next particle of its slot, or NoParticle.
const uint LinkNext = 1;
// How crowded its contacts with the other particles were (see ParticlePairs.glsl), as the bits of a float: in one of the last two
// substeps, and in the other. 0 when it touched none.
const uint LinkCrowding = 2;
// Where it was when it was added, as the bits of three floats: how far two particles of an object are when it is at rest.
const uint LinkRest = 4;
// How far from the other particles of its group it is kept, as the bits of a float: from the ones that are further than that
// when the object is at rest. 0: it goes through them all.
const uint LinkSelfDistance = 7;

// How far a particle of an object that is kept out of itself goes in a substep at the most, of the distance it is kept at: see
// ParticleSolver::SelfTravelShare.
const float SelfTravelShare = 0.2;

layout (std430, binding = 6) buffer Links { uint links[]; };
// The first particle of each slot, or NoParticle.
layout (std430, binding = 7) buffer Heads { uint heads[]; };

const uint NoParticle = 0xFFFFFFFFu;

// 1 / the side of a cell: at least the largest distance at which two particles touch.
uniform float InverseCellSize;
// The slots are a power of two: this is one less than them.
uniform uint SlotMask;

// Whether a particle is in the grid, and looks for the ones it touches: one that collides, with the others or with the ones of
// its group, and has something to touch. radius: its own.
bool Searches(const uint particle, const float radius) {
    const uint groupAndBit = links[LinksPerParticle * particle + LinkGroup];
    const bool collides = radius > 0.0 || links[LinksPerParticle * particle + LinkSelfDistance] != 0u;
    return collides && (groupAndBit == 0u || (groupAndBit & SearchesBit) != 0u);
}

// How far a particle is taken out of an overlap with a collider that was already there, in a substep: all the way, but for one
// of an object that is kept out of itself, which goes no further than it may travel.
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
    // The slot is the low bits, which so far come only from the low bits of the cell: mixed with the high ones.
    hash ^= hash >> 16;
    hash *= 0x85EBCA6Bu;
    hash ^= hash >> 13;
    hash *= 0xC2B2AE35u;
    hash ^= hash >> 16;
    return hash & SlotMask;
}
