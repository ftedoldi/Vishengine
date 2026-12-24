#pragma once

#include <entt/entt.hpp>

/**
 * \brief Fits the shadow maps to what the active camera sees: each covers a part of the view, the near ones small and
 *  fine, the far ones large. The shadows do not tremble when the camera moves or turns.
 */
// reads: ShadowCascade, DirectionalLight, ActiveCameraTag, WorldTransform
// writes: ViewTransform (of the cascades), Projection (of the cascades)
namespace ShadowCascadeSystem {

/**
 * \brief Brings the shadow maps up to date. It runs in every frame, after TransformSystem and CameraProjectionSystem.
 *  Without an active camera they stay where they are.
 * \param registry The registry of the scene.
 */
void Update(entt::registry& registry);

}
