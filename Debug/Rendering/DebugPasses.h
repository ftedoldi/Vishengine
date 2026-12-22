#pragma once

#include "Components/RenderingComponents.h"
#include "DataStructures/Frustum.h"

#include <entt/entt.hpp>

/**
 * \brief What the systems that draw a debug layer have in common, besides RenderPasses.
 */
namespace VE::DebugPasses {

/**
 * \brief Finds the frustum that the culling view of a target shows: the one of its DebugView if it has one, otherwise
 *  the one of its viewpoint.
 * \param registry The registry of the scene.
 * \param targetEntity The entity of the target.
 * \param target The target. Its viewpoint is one: see RenderPasses::IsViewpoint().
 * \return The frustum, in the world.
 */
[[nodiscard]] Frustum GetShownCullingFrustum(const entt::registry& registry, entt::entity targetEntity, const RenderTarget& target);

}
