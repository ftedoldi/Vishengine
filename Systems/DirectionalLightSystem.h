#pragma once

#include <entt/entt.hpp>

/**
 * \brief Moves the viewpoint that the shadows of each directional light are seen from with the active camera, so that
 *  they are always there around it. The WorldTransform of the light does not change.
 */
// reads: Camera, ActiveCameraTag, DirectionalLight, WorldTransform
// writes: ViewTransform (of the lights), Projection (of the lights)
namespace DirectionalLightSystem {

/**
 * \brief Brings the viewpoints of the shadows up to date. It runs in every frame, after TransformSystem.
 * \param registry The registry of the scene.
 */
void Update(entt::registry& registry);

}
