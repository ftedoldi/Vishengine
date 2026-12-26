#pragma once

#include "Platform/Gpu/GpuBuffer.h"
#include "Platform/Gpu/GpuDevice.h"
#include "Platform/Gpu/GpuImage.h"
#include "Rendering/AtmosphereTables.h"
#include "Rendering/PipelineSet.h"
#include "Rendering/SkyData.h"

#include <optional>

/**
 * \brief The sky on the GPU: the light that comes from each direction, and how much of it a surface takes. Whoever uses them
 *  does not know what the sky is made of. See "The sky" in Docs/Rendering.md.
 */
class Sky {
public:
    /**
     * \brief Makes a sky without light, until Update().
     * \param device The GPU device. It outlives the sky.
     */
    explicit Sky(GpuDevice& device);

    /**
     * \brief Brings the sky up to date. When nothing changed it does nothing.
     * \param sky What the sky is.
     * \param pipelines The pipelines to make it with.
     */
    void Update(const SkyData& sky, const PipelineSet& pipelines);

    /**
     * \brief Binds the light that comes from the sky, which the shaders of the scene read: from each direction, and from all.
     */
    void BindLight() const;

    /**
     * \brief Draws the sky on the render target, where the depths are the farthest. The camera and the fog are the ones
     *  of the view, and the light of the sky is bound.
     * \param pipelines The pipelines to draw it with.
     */
    void Draw(const PipelineSet& pipelines) const;

    /**
     * \brief Gives the light that comes from each direction, without the disk of the sun.
     * \return A cube map of linear colors, that can be more than 1.
     */
    [[nodiscard]] const GpuImage& GetEnvironmentMap() const;

private:
    void _bindTables() const;

    GpuDevice& _device;

    AtmosphereTables _atmosphere;

    GpuImage _environmentMap;

    GpuBuffer _irradiance;

    // None before the first update.
    std::optional<SkyData> _data{};
};
