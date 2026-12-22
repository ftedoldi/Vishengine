#pragma once

#include <entt/entt.hpp>

/**
 * \brief The signals of the registry that keep something outside of it in step with the components, when that cannot
 *  wait for a system. They only keep things consistent: no logic belongs here.
 */
namespace RegistryBindings {

/**
 * \brief Keeps the octree of the scene in step: who loses its OctreeLocation leaves it at once, and who may have to
 *  enter it is in SpatialCandidates. Connecting twice is the same as once.
 * \param registry The registry of the scene. The octree may be added to it later.
 */
void ConnectOctree(entt::registry& registry);

}
