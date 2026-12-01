#pragma once

#include <entt/entt.hpp>

// Destroys the entities marked with a DeadTag, with their subtrees. At the end of the frame, when nothing is iterated.
// reads: DeadTag, MeshNode
// writes: Relationship (of the parents; every component of the destroyed entities goes with them)
namespace DestroyDeadSystem {

void Update(entt::registry& registry);

}
