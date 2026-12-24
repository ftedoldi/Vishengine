#pragma once

#include "AssetStores/AssetLibrary.h"
#include "Platform/Gpu/GpuDevice.h"
#include "CameraBuffer.h"
#include "FramebufferStore.h"
#include "GpuScene.h"
#include "RenderShaders.h"
#include "SceneTargets.h"

/**
 * \brief What the rendering systems share on the GPU. What it knows of the scene comes from the registry.
 */
struct RenderContext {
    GpuDevice& Device;
    const AssetLibrary& Assets;
    const RenderShaders& Shaders;
    FramebufferStore& Framebuffers;

    GpuScene Scene;

    CameraBuffer Camera;

    SceneTargets Targets;
};
