#pragma once

#include "Platform/Gpu/GpuDevice.h"
#include "Platform/Gpu/GpuImage.h"
#include "Platform/Gpu/GpuSampler.h"
#include "Rendering/PipelineSet.h"

#include <cstdint>
#include <map>
#include <utility>

/**
 * \brief Makes the depth pyramid of a view: an image of many sizes, where each level is half the one before and each texel has
 *  the farthest of the depths under it. See "What is hidden" in Docs/Rendering.md.
 */
class DepthPyramids {
public:
    /**
     * \brief Makes no pyramid.
     * \param device The GPU device. It outlives the pyramids.
     */
    explicit DepthPyramids(GpuDevice& device);

    /**
     * \brief Makes the pyramid of an image of depths, as they are now. The views of about the same size share one.
     * \param depth The depths, with one or with VE::Scene::SampleCount samples in each texel.
     * \param pipelines The pipelines of the GPU.
     * \return An image whose sides are powers of two, smaller than the ones of the depths, down to a level of a texel. It is
     *  of these depths until the next call.
     */
    [[nodiscard]] const GpuImage& Build(const GpuImage& depth, const PipelineSet& pipelines);

private:
    // An image for the pyramid, made now if none has its size.
    [[nodiscard]] const GpuImage& _prepare(uint32_t width, uint32_t height);

    GpuDevice& _device;

    GpuSampler _sampler{};

    // By the width and the height of the first level.
    std::map<std::pair<uint32_t, uint32_t>, GpuImage> _images{};
};
