#include "DepthPyramids.h"

#include "Platform/Gpu/GpuCommands.h"
#include "Platform/Gpu/GpuFormat.h"
#include "Shaders/GlslShaders/Common/Bindings.h"
#include "Shaders/GlslShaders/Common/ComputeGroups.h"

#include <glm/vec2.hpp>

#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>

namespace {

// The block PushConstants of DepthReduction.glsl (std140).
struct ReductionConstants {
    glm::ivec2 SourceSize{};
    glm::ivec2 LevelSize{};
    int32_t SourceLevel{};
};

static_assert(offsetof(ReductionConstants, LevelSize) == 8 && offsetof(ReductionConstants, SourceLevel) == 16);

// So that each level after the first is exactly half the one before.
uint32_t FindPowerOfTwoBelow(const uint32_t size) {
    return size > 1 ? std::bit_floor(size - 1) : 1;
}

glm::ivec2 SizeOf(const GpuImage& image, const uint32_t level) {
    return {std::max(1u, image.GetWidth() >> level), std::max(1u, image.GetHeight() >> level)};
}

}

DepthPyramids::DepthPyramids(GpuDevice& device)
    : _device{device}, _sampler{device.GetSampler({.MinFilter = TextureFilter::Nearest, .MagFilter = TextureFilter::Nearest})} {}

const GpuImage& DepthPyramids::Build(const GpuImage& depth, const PipelineSet& pipelines) {
    const GpuImage& levels{_prepare(FindPowerOfTwoBelow(depth.GetWidth()), FindPowerOfTwoBelow(depth.GetHeight()))};
    auto& commands{_device.GetCommands()};
    const auto reduce{[&](const ReductionConstants& constants, const uint32_t level) {
        commands.BindStorageImage(VE::Bindings::DepthPyramidLevelBinding, levels, level);
        commands.SetPushConstants(constants);
        const auto groups{(constants.LevelSize + VE::Compute::ImageGroupSize - 1) / VE::Compute::ImageGroupSize};
        commands.Dispatch(static_cast<uint32_t>(groups.x), static_cast<uint32_t>(groups.y));
    }};

    commands.Use(depth.GetSamples() > 1 ? pipelines.ReduceDepthSamples : pipelines.ReduceDepth);
    commands.BindTexture(VE::Bindings::DepthPyramidSourceBinding, depth, _sampler);
    reduce({.SourceSize = SizeOf(depth, 0), .LevelSize = SizeOf(levels, 0)}, 0);

    commands.Use(pipelines.ReduceDepth);
    commands.BindTexture(VE::Bindings::DepthPyramidSourceBinding, levels, _sampler);
    for (uint32_t level{1}; level < levels.GetMipLevels(); ++level) {
        reduce({.SourceSize = SizeOf(levels, level - 1), .LevelSize = SizeOf(levels, level), .SourceLevel = static_cast<int32_t>(level - 1)}, level);
    }
    // The shaders of the scene find the textures of the materials there.
    commands.UnbindTexture(VE::Bindings::DepthPyramidSourceBinding);
    return levels;
}

const GpuImage& DepthPyramids::_prepare(const uint32_t width, const uint32_t height) {
    return _images
        .try_emplace({width, height}, _device, GpuImageSpec{.Width = width,
                                                             .Height = height,
                                                             .Format = GpuFormat::R32Float,
                                                             .MipLevels = static_cast<uint32_t>(std::bit_width(std::max(width, height))),
                                                             .Usage = GpuImageUsage::Sampled | GpuImageUsage::Storage})
        .first->second;
}
