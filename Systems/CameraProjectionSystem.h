#pragma once

#include <entt/entt.hpp>

/**
 * \brief Keeps the projection of the cameras in step with their settings and with the size of the viewport they draw
 *  into. A camera that draws into none keeps the projection it has.
 */
// reads: Camera, RenderTarget, ViewportSizes (resource)
// writes: Projection
namespace CameraProjectionSystem {

/**
 * \brief Brings the projections of the cameras up to date.
 * \param registry The registry of the scene.
 */
void Update(entt::registry& registry);

}
