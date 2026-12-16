#pragma once

#include "Core/Reflection/Annotations.h"

// The meshes of its entity, a mesh node, as two-sided surfaces the particles stay out of. Read once: moving vertices are not
// followed. Costly: prefer spheres, boxes and capsules for what moves. See Docs/Physics.md.
struct VE_COMPONENT(.Category = VE::Reflection::ComponentCategory::Physics,
                    .Description = "The triangles of its meshes, each with two sides: the particles stay on the side they come from. "
                                   "Nothing is inside.") MeshCollider {};
