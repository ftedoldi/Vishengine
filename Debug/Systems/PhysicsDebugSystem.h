#pragma once

#include <entt/entt.hpp>

/**
 * \brief Makes the debug lines of the physics, when DebugShowFlags asks for them. It runs before DebugPassSystem, which
 *  draws them. See Docs/Rendering.md.
 */
// reads: ParticleBody, PlaneCollider, RelativeTransform, Relationship, DebugShowFlags (resource), PhysicsState (resource),
//        PhysicsColliders (resource), PhysicsEffectsState (resource)
// writes: DebugLines (resource), ParticleLines (resource)
namespace PhysicsDebugSystem {

/**
 * \brief Shows what the physics simulates, as its last update left it.
 * \param registry The registry of the scene.
 */
void Update(entt::registry& registry);

}
