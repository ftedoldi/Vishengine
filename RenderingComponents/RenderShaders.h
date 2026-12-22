#pragma once

#include "Platform/Gpu/GpuPipeline.h"

#include <filesystem>

class GpuDevice;

// The pipelines of the rendering systems.
struct RenderShaders {
    // spirvDirectory: where the compiled shaders are. cullingShader: to use another one, instead of the one in the folder.
    RenderShaders(GpuDevice& device, const std::filesystem::path& spirvDirectory, const std::filesystem::path& cullingShader = {});

    GpuPipeline Scene;
    GpuPipeline Shadow;
    // Compute shader.
    GpuPipeline Culling;
    GpuPipeline Picking;
};
