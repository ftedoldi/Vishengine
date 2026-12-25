#include "DepthPyramid.h"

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

DepthPyramid::DepthPyramid(GpuDevice& device)
    : _device{device}, _sampler{device.GetSampler({.MinFilter = TextureFilter::Nearest, .MagFilter = TextureFilter::Nearest})} {}

void DepthPyramid::Build(const GpuImage& depth, const PipelineSet& pipelines) {
    _resize(depth);
    auto& commands{_device.GetCommands()};
    const auto reduce{[&](const ReductionConstants& constants, const uint32_t level) {
        commands.BindStorageImage(VE::Bindings::DepthPyramidLevelBinding, _levels, level);
        commands.SetPushConstants(constants);
        const auto groups{(constants.LevelSize + VE::Compute::ImageGroupSize - 1) / VE::Compute::ImageGroupSize};
        commands.Dispatch(static_cast<uint32_t>(groups.x), static_cast<uint32_t>(groups.y));
    }};

    commands.Use(depth.GetSamples() > 1 ? pipelines.ReduceDepthSamples : pipelines.ReduceDepth);
    commands.BindTexture(VE::Bindings::DepthPyramidSourceBinding, depth, _sampler);
    reduce({.SourceSize = SizeOf(depth, 0), .LevelSize = SizeOf(_levels, 0)}, 0);

    commands.Use(pipelines.ReduceDepth);
    commands.BindTexture(VE::Bindings::DepthPyramidSourceBinding, _levels, _sampler);
    for (uint32_t level{1}; level < _levels.GetMipLevels(); ++level) {
        reduce({.SourceSize = SizeOf(_levels, level - 1), .LevelSize = SizeOf(_levels, level), .SourceLevel = static_cast<int32_t>(level - 1)}, level);
    }
    // The shaders of the scene find the textures of the materials there.
    commands.UnbindTexture(VE::Bindings::DepthPyramidSourceBinding);
}

const GpuImage& DepthPyramid::GetImage() const {
    return _levels;
}

void DepthPyramid::_resize(const GpuImage& depth) {
    const auto width{FindPowerOfTwoBelow(depth.GetWidth())};
    const auto height{FindPowerOfTwoBelow(depth.GetHeight())};
    if (_levels.IsEmpty() || _levels.GetWidth() != width || _levels.GetHeight() != height) {
        _levels = GpuImage{_device, {.Width = width,
                                     .Height = height,
                                     .Format = GpuFormat::R32Float,
                                     .MipLevels = static_cast<uint32_t>(std::bit_width(std::max(width, height))),
                                     .Usage = GpuImageUsage::Sampled | GpuImageUsage::Storage}};
    }
}
