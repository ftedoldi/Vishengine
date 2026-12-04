#pragma once

// The meshes of its entity, which must be a mesh node, as surfaces that the particles cannot go through: scenery, a floor that is
// not flat, a wall. Each triangle has two sides, and nothing is inside: a particle stays on the side of the surface it comes from,
// as far from it as its radius. It follows its entity, with its scale: what it meets on the way gets its motion, and what lies on it
// is carried by it.
// The triangles are read from the meshes when the collider is first seen: a mesh whose vertices are moved afterwards, as the one
// of a cloth, is not followed. For something that moves, a few spheres, boxes and capsules cost much less: every particle near a
// mesh looks for its nearest triangle in every substep.
struct MeshCollider {};
