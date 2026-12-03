// The grid in which the particles that collide are looked for, for the shaders of the contacts between particles, which include
// this file. Space is divided into cubic cells, and each cell is hashed into a slot of a table, as in SpatialHash: the grid has no
// bounds. The particles of a slot are a list: the table has the first, and each particle has the next. Two cells may share a slot.
// See GpuParticleSolver.

// Four numbers for each particle, at 4 * particle + these.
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

layout (std430, binding = 6) buffer Links { uint links[]; };
// The first particle of each slot, or NoParticle.
layout (std430, binding = 7) buffer Heads { uint heads[]; };

const uint NoParticle = 0xFFFFFFFFu;

// 1 / the side of a cell: at least the largest distance at which two particles touch.
uniform float InverseCellSize;
// The slots are a power of two: this is one less than them.
uniform uint SlotMask;

// Whether a particle that collides is in the grid, and looks for the ones it touches. groupAndBit: its number at LinkGroup.
bool Searches(const uint groupAndBit) {
    return groupAndBit == 0u || (groupAndBit & SearchesBit) != 0u;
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
