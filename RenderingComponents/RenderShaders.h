#pragma once

#include "Platform/Gpu/GpuDevice.h"
#include "Platform/Gpu/GpuPipeline.h"

#include <filesystem>

/// @brief The pipelines that draw the scene and what is drawn over it, made for the formats of VE::RenderFormats.
struct RenderShaders {
    /// @param spirvDirectory Where the compiled shaders are.
    /// @param cullingShader Another one to use instead of the one in the folder. Empty for none.
    RenderShaders(GpuDevice& device, const std::filesystem::path& spirvDirectory, const std::filesystem::path& cullingShader = {});

    GpuPipeline Scene;
    GpuPipeline Shadow;
    GpuPipeline Picking;
    /// @brief A compute shader, for GpuScene::Cull().
    GpuPipeline Culling;
    /// @brief For LineDrawer.
    GpuPipeline Lines;
    /// @brief For ParticleLineDrawer.
    GpuPipeline ParticleLines;
};
