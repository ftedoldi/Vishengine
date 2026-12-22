#pragma once

#include "AssetStores/Handle.h"
#include "Platform/Gpu/Framebuffer.h"

#include <glm/vec2.hpp>

#include <flat_map>

// The size, in pixels, of the viewports that display a framebuffer: the framebuffer, and the projection of the cameras that render
// into it, follow. Written by the application.
struct ViewportSizes {
    // A flat map: there are a few of them, read in every frame.
    std::flat_map<Handle<Framebuffer>, glm::ivec2> Sizes{};
};
