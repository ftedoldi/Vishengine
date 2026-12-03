// The grid in which the particles that collide are looked for, for the shaders of the contacts between particles, which include
// this file. Space is divided into cubic cells, and each cell is hashed into a slot of a table, as in SpatialHash: the grid has no
// bounds. The particles of a slot are a list: the table has the first, and each particle has the next. Two cells may share a slot.
// See GpuParticleSolver.

// Four numbers for each particle, at 4 * particle + these.
// Its group: the particles of a group do not collide with each other; 0 is no group, they collide with everything.
const uint LinkGroup = 0;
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

ivec3 CellOf(const vec3 position) {
    return ivec3(floor(position * InverseCellSize));
}

uint SlotOf(const ivec3 cell) {
    // Large primes, multiplied as unsigned numbers, which wrap around instead of overflowing.
    const uvec3 hashed = uvec3(cell) * uvec3(92837111u, 689287499u, 283923481u);
    return (hashed.x ^ hashed.y ^ hashed.z) & SlotMask;
}
