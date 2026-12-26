#pragma once

#include "Platform/Gpu/GpuDevice.h"
#include "Platform/Gpu/GpuImage.h"
#include "Platform/Gpu/GpuSampler.h"
#include "Rendering/PipelineSet.h"
#include "Rendering/SkyData.h"

#include <optional>

/**
 * \brief What the shaders of the sky read of an atmosphere: how much of the light is left on its way through the air, and how
 *  much comes from each direction. See "The sky" in Docs/Rendering.md.
 */
class AtmosphereTables {
public:
    /**
     * \brief Makes the tables, whose contents are undefined until Update().
     * \param device The GPU device. It outlives the tables.
     */
    explicit AtmosphereTables(GpuDevice& device);

    /**
     * \brief Brings the tables up to date. The ones that nothing changed for are not made again.
     * \param sky The sky, which is an atmosphere.
     * \param pipelines The pipelines to make them with.
     */
    void Update(const SkyData& sky, const PipelineSet& pipelines);

    /**
     * \brief Binds the tables that the shaders read which draw the sky.
     */
    void Bind() const;

private:
    // Makes a table from the ones that are bound.
    void _write(const GpuImage& table, const GpuPipeline& pipeline, const SkyData& sky) const;

    GpuDevice& _device;

    GpuSampler _sampler;

    GpuImage _transmittance;

    GpuImage _multipleScattering;

    GpuImage _skyView;

    // What the tables were made for.
    std::optional<SkyData> _sky{};
};
