#pragma once

#include "Core/Reflection/Annotations.h"

/**
 * \brief Marks an entity whose rope, cloth or loose particles are an effect, only to be seen: the colliders push it, it
 *  pushes nothing, and the game cannot read where it is. For many particles, as debris or sand. See Docs/Physics.md.
 */
struct VE_COMPONENT(.Label = "Physics Effect", .Category = VE::Reflection::ComponentCategory::Physics,
                    .Description = "Only to be seen, for many particles: the colliders push it, it pushes nothing, and the game cannot "
                                   "read where it is.") PhysicsEffectTag {};
