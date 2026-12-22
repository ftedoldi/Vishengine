#pragma once

#include "RenderingComponents/RenderContext.h"

#include <entt/entt.hpp>

/**
 * \brief Draws the shadow maps.
 */
// reads: RenderTarget, ViewTransform, Projection, GpuScene (GPU)
// writes: Framebuffer (GPU)
namespace ShadowPassSystem {

/**
 * \brief Draws the scene as the lights see it, in the shadow maps.
 * \param registry The registry of the scene.
 * \param context What the rendering systems share. Its scene is up to date.
 */
void Update(const entt::registry& registry, RenderContext& context);

}
