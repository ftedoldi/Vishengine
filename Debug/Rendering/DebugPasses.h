#pragma once

#include "Components/RenderingComponents.h"
#include "DataStructures/Frustum.h"

#include <entt/entt.hpp>

/**
 * @brief What the systems that draw a debug layer have in common, on top of RenderPasses.
 */
namespace VE::DebugPasses {

/**
 * @brief The frustum whose culling the layer DebugFrustumIntersections shows in a target.
 * @param registry Registry of the target.
 * @param targetEntity Entity of the target, which may have a DebugView.
 * @param target A target whose Viewpoint is one (see RenderPasses::IsViewpoint).
 * @return The frustum of the ShownCullingViewpoint of its DebugView, or of its Viewpoint when that is not a viewpoint.
 */
[[nodiscard]] Frustum GetShownCullingFrustum(const entt::registry& registry, entt::entity targetEntity, const RenderTarget& target);

}
