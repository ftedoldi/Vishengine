#pragma once

#include "AssetStores/Handle.h"

#include <glm/vec2.hpp>

#include <map>

class Framebuffer;

// The size, in pixels, of the viewports that display a framebuffer: the framebuffer, and the projection of the cameras that render
// into it, follow. Written by the application.
struct ViewportSizes {
    std::map<Handle<Framebuffer>, glm::ivec2> Sizes{};
};
