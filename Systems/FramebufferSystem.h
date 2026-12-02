#pragma once

#include "RenderingComponents/RenderContext.h"

#include <entt/entt.hpp>

// Prepares the framebuffers of the frame: they follow the size of the viewports that display them, and are cleared.
// reads: RenderTarget, ViewTransform, Projection, ViewportSizes (resource)
// writes: Framebuffer (GPU)
namespace FramebufferSystem {

void Update(const entt::registry& registry, RenderContext& context);

}
