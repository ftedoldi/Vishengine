#pragma once

#include "AssetStores/Handle.h"
#include "Platform/Gpu/Framebuffer.h"

/**
 * \brief The framebuffers that the panels show.
 */
struct EditorViewports {
    Handle<Framebuffer> Scene{};
    Handle<Framebuffer> CullingDebug{};
};
