#pragma once

#include "AssetStores/Handle.h"
#include "Platform/Gpu/Framebuffer.h"

#include <glm/vec2.hpp>

#include <flat_map>

/**
 * \brief The sizes of the viewports that show a framebuffer. The framebuffer follows its own, and so does the
 *  projection of the cameras that are drawn into it.
 */
struct ViewportSizes {
    /**
     * \brief The size of the viewport of each framebuffer, in pixels.
     */
    std::flat_map<Handle<Framebuffer>, glm::ivec2> Sizes{};
};
