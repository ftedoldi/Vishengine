#pragma once

#include "Rendering/RenderContext.h"

#include <entt/entt.hpp>

/**
 * \brief Draws the depths and the normals of the scene before its light, which is then computed only for what is seen.
 */
// reads: View, ViewTransform, Projection, GpuScene (GPU), CullingSettings (resource)
// writes: SceneTarget (GPU)
namespace DepthPrepassSystem {

/**
 * \brief Draws the opaque and the masked surfaces that are not hidden, in the views that show the scene. The blended ones hide
 *  nothing.
 * \param registry The registry of the scene.
 * \param context What the rendering systems share. Its scene is up to date.
 */
void Update(const entt::registry& registry, RenderContext& context);

}
