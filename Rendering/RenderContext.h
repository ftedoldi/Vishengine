#pragma once

#include "AssetStores/AssetLibrary.h"
#include "Platform/Gpu/GpuDevice.h"
#include "CameraBuffer.h"
#include "DepthPyramids.h"
#include "FramebufferStore.h"
#include "GpuScene.h"
#include "PipelineSet.h"
#include "SceneTargets.h"
#include "Sky.h"

/**
 * \brief What the rendering systems share on the GPU. What it knows of the scene comes from the registry.
 */
struct RenderContext {
    GpuDevice& Device;
    const AssetLibrary& Assets;
    const PipelineSet& Pipelines;
    FramebufferStore& Framebuffers;

    GpuScene Scene;

    CameraBuffer Camera;

    SceneTargets Targets;

    DepthPyramids Pyramids;

    Sky Sky;
};
