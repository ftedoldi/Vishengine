#pragma once

#include "AssetStores/Handle.h"

class Framebuffer;

// The framebuffers displayed by the panels.
struct EditorViewports {
    Handle<Framebuffer> Scene{};
    Handle<Framebuffer> CullingDebug{};
};
