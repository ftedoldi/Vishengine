#pragma once

#include "Platform/Gpu/GpuDevice.h"
#include "Platform/Gpu/GpuImage.h"
#include "Platform/Gpu/GpuSampler.h"
#include "Rendering/PipelineSet.h"

/**
 * \brief The depths of a view at many sizes: each level is half the one before, and each of its texels has the farthest of the
 *  depths under it. What is further than that is hidden there. See "What is hidden" in Docs/Rendering.md.
 */
class DepthPyramid {
public:
    /**
     * \brief Makes a pyramid of nothing.
     * \param device The GPU device. It outlives the pyramid.
     */
    explicit DepthPyramid(GpuDevice& device);

    /**
     * \brief Makes the levels from an image of depths, as they are now.
     * \param depth The depths, with one or with VE::Scene::SampleCount samples in each texel.
     * \param pipelines The pipelines of the GPU.
     */
    void Build(const GpuImage& depth, const PipelineSet& pipelines);

    /**
     * \brief Gives the levels.
     * \return An image whose sides are powers of two, smaller than the ones of the depths, down to a level of a texel. Empty
     *  before Build(). Valid until the next one.
     */
    [[nodiscard]] const GpuImage& GetImage() const;

private:
    // Another image, when the depths have another size.
    void _resize(const GpuImage& depth);

    GpuDevice& _device;

    GpuSampler _sampler{};

    GpuImage _levels{};
};
