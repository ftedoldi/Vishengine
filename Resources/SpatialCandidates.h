#pragma once

#include <entt/entt.hpp>

/**
 * \brief Names registry.storage<entt::reactive>(SpatialCandidates): the living entities that got a box or a world
 *  transform since the last update of the octree, and may have to enter it. TransformChanges has the ones that moved.
 */
inline constexpr entt::id_type SpatialCandidates{entt::hashed_string::value("SpatialCandidates")};
