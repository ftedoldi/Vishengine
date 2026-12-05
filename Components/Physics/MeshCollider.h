#pragma once

// The meshes of its entity, a mesh node, as two-sided surfaces the particles stay out of. Read once: moving vertices are not
// followed. Costly: prefer spheres, boxes and capsules for what moves. See Docs/Physics.md.
struct MeshCollider {};
