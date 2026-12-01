#pragma once

#include "Components/RenderingComponents.h"

#include <ankerl/unordered_dense.h>
#include <glm/vec2.hpp>

// The size, in pixels, of the editor viewports that display a framebuffer: the framebuffer, and the projection of the cameras
// that render into it, follow. Written by the editor panels.
struct ViewportSizes {
    ankerl::unordered_dense::map<FramebufferID, glm::ivec2> Sizes{};
};
