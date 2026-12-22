#pragma once

#include <entt/entt.hpp>

namespace EntityUtils {

/**
 * \brief Destroys an entity with its whole subtree: its children, and the meshes of all of them. Not while a view that
 *  has one of them is iterated: there, give the entity a DeadTag.
 * \param registry The registry of the scene.
 * \param entity The entity to destroy. Nothing happens if it does not exist.
 */
void DestroyHierarchy(entt::registry& registry, entt::entity entity);

}
