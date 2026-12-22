#pragma once

#include "RenderingComponents/RenderContext.h"

#include <entt/entt.hpp>

/**
 * \brief Prepares the framebuffers of the frame: they take the size of the viewports that show them, and are cleared.
 */
// reads: RenderTarget, ViewTransform, Projection, ViewportSizes (resource)
// writes: Framebuffer (GPU)
namespace FramebufferSystem {

/**
 * \brief Prepares the framebuffers, before anything is drawn. A target that has no viewpoint any more is not cleared.
 * \param registry The registry of the scene.
 * \param context What the rendering systems share.
 */
void Update(const entt::registry& registry, RenderContext& context);

}
