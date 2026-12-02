#pragma once

#include "Components/Physics/Rope.h"

#include <entt/entt.hpp>

// The only place that knows which components a simulated object is made of.
namespace PhysicsFactory {

// Makes entity a rope that hangs from it (see Rope), with its transform and a small box to pick it with. PhysicsSystem makes its particles
// in its next update.
void AddRope(entt::registry& registry, entt::entity entity, const Rope& rope = {});

}
