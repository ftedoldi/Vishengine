---
name: many-colliders-array-per-kind
description: "Solids are a pose plus a std::variant of shapes; at thousands of colliders, store them in one array per kind (and cull them)"
metadata:
  node_type: memory
  type: project
  originSessionId: d0ab118f-c927-42ac-bac3-c46ac58ec9e5
  modified: 2026-12-05T11:11:01.270Z
---

Decided with the user on 2026-12-05 (revised the same day): a solid is a pose (`Position`, `Rotation`) plus `SolidShape`, a `std::variant` of one struct per kind with only its own sizes (`SolidSphere`, `SolidBox`, `SolidCapsule`, `SolidMesh`), visited with overloads. The user rejected the earlier single struct with an `enum class` kind and the fields of every kind as an antipattern; the variant costs the same as enum + switch. Planes stay apart, and the code shared by planes and solids is the template + concept `KinematicColliders<T>`. No `virtual`. If a scene needs thousands of colliders, switch to one array per kind (spheres, boxes, capsules, meshes, planes each in their own loop: no jump per element, SIMD possible, no divergence on the GPU), as Bepu Physics v2 does (`ShapeBatch<TShape>`, `TypedIndex`).

**Why:** with few colliders a jump per particle and collider costs nothing; with thousands the jump, the size of the largest kind and the loop itself cost.

**How to apply:** when colliders reach thousands, also add culling, and not only the per-kind arrays. Today every particle is tested against every collider in every substep (O(particles x colliders)), so a spatial structure of the colliders is needed: a BVH or a grid, or reuse the octree. Cases where it happens:
- a city or level built from many primitives (e.g. the Venezia scene, every building a box);
- rigid bodies, once they exist, when every crate or debris piece becomes a collider for the particles;
- many props with MeshColliders;
- trees or poles as capsules for cloth and particles;
- voxel or procedural worlds.

See [[engine-purpose]], [[keep-cpu-solver]].
