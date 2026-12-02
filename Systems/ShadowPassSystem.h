#pragma once

#include "RenderingComponents/RenderContext.h"

#include <entt/entt.hpp>

// Draws the shadow maps.
// reads: RenderTarget, ViewTransform, Projection, GpuScene (GPU)
// writes: Framebuffer (GPU)
namespace ShadowPassSystem {

void Update(const entt::registry& registry, RenderContext& context);

}
