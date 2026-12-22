#pragma once

#include "AssetStores/Handle.h"
#include "Platform/Gpu/Framebuffer.h"

// The framebuffers displayed by the panels.
struct EditorViewports {
    Handle<Framebuffer> Scene{};
    Handle<Framebuffer> CullingDebug{};
};
