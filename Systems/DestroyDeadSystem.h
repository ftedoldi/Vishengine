#pragma once

#include <entt/entt.hpp>

/**
 * \brief Destroys the entities marked with a DeadTag, with their subtrees. It runs at the end of the frame, when
 *  nothing goes through the entities.
 */
// reads: DeadTag, MeshNode
// writes: Relationship (of the parents; every component of the destroyed entities goes with them)
namespace DestroyDeadSystem {

/**
 * \brief Destroys the entities that are marked now.
 * \param registry The registry of the scene.
 */
void Update(entt::registry& registry);

}
