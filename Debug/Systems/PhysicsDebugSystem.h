#pragma once

#include <entt/entt.hpp>

// When DebugShowFlags::PhysicsLines is on, shows what the physics simulates, where PhysicsState says: a line along each
// constraint, a cross on each particle that collides, a grid on each plane, the shape of each solid. The particles that are on the
// GPU are drawn from its buffers: it says which in ParticleLines. Before DebugPassSystem, which draws them. See Docs/Debug.md.
// reads: ParticleBody, PlaneCollider, RelativeTransform, Relationship, DebugShowFlags (resource), PhysicsState (resource)
// writes: DebugLines (resource), ParticleLines (resource)
namespace PhysicsDebugSystem {

void Update(entt::registry& registry);

}
