#pragma once

#include "Components/RenderingComponents.h"
#include "DataStructures/Frustum.h"

#include <entt/entt.hpp>

/**
 * \brief What the systems that draw a debug layer have in common, besides RenderPasses.
 */
namespace VE::DebugPasses {

/**
 * \brief Finds the frustum that the culling layer of a view shows: the one of its DebugView if it has one, otherwise
 *  the one of its viewpoint.
 * \param registry The registry of the scene.
 * \param viewEntity The entity of the view.
 * \param view The view. Its viewpoint is one: see RenderPasses::IsViewpoint().
 * \return The frustum, in the world.
 */
[[nodiscard]] Frustum GetShownCullingFrustum(const entt::registry& registry, entt::entity viewEntity, const View& view);

/**
 * \brief Finds the view whose culling the culling layer of a view shows: the one that draws the scene from the viewpoint of
 *  GetShownCullingFrustum().
 * \param registry The registry of the scene.
 * \param viewEntity The entity of the view that shows it.
 * \param view The view that shows it. Its viewpoint is one: see RenderPasses::IsViewpoint().
 * \return The view, null when the scene is not drawn from there.
 */
[[nodiscard]] const View* FindShownView(const entt::registry& registry, entt::entity viewEntity, const View& view);

}
