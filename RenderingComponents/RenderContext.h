#pragma once

#include "AssetStores/AssetLibrary.h"
#include "CameraBuffer.h"
#include "FramebufferStore.h"
#include "GpuScene.h"
#include "RenderShaders.h"

class GpuDevice;

// The GPU resources shared by the rendering systems. Nothing about the scene that is not in the registry.
struct RenderContext {
    GpuDevice& Device;
    const AssetLibrary& Assets;
    const RenderShaders& Shaders;
    FramebufferStore& Framebuffers;

    GpuScene Scene;

    CameraBuffer Camera;
};
