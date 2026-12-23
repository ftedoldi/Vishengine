#pragma once

#include "Core/Reflection/Annotations.h"

/**
 * \brief Makes the meshes of its entity, a mesh node, surfaces that stop the particles from both sides. Vertices that
 *  move are not followed. Costly: for what moves, prefer the simple shapes. See Docs/Physics.md.
 */
struct VE_COMPONENT(.Category = VE::Reflection::ComponentCategory::Physics,
                    .Description = "The triangles of its meshes, each with two sides: the particles stay on the side they come from. "
                                   "Nothing is inside.") MeshCollider {};
