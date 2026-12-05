#pragma once

#include "AssetStores/AssetLibrary.h"
#include "CameraBuffer.h"
#include "FramebufferStore.h"
#include "GpuScene.h"
#include "RenderShaders.h"

// The GPU resources shared by the rendering systems. Nothing about the scene that is not in the registry.
struct RenderContext {
    const AssetLibrary& Assets;
    const RenderShaders& Shaders;
    FramebufferStore& Framebuffers;

    GpuScene Scene;

    CameraBuffer Camera{};
};
