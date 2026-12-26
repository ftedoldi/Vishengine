#pragma once

#include "Platform/Gpu/GpuBuffer.h"
#include "Platform/Gpu/GpuDevice.h"
#include "Platform/Gpu/GpuImage.h"
#include "Rendering/PipelineSet.h"
#include "Resources/SkySettings.h"

#include <glm/vec3.hpp>

#include <optional>

/**
 * \brief What the shaders are told of the sky: the block PushConstants of Sky.glsl.
 */
struct SkyData {
    /**
     * \brief The light that comes from every direction, linear.
     */
    glm::vec3 Color{};
    float Padding{};

    bool operator==(const SkyData&) const = default;
};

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
     * \param settings What the sky is.
     * \param pipelines The pipelines to make it with.
     */
    void Update(const SkySettings& settings, const PipelineSet& pipelines);

    /**
     * \brief Binds the ambient light, which the shaders of the scene read.
     */
    void BindIrradiance() const;

    /**
     * \brief Gives what the shaders that draw the sky are told.
     * \return Their push constants.
     */
    [[nodiscard]] const SkyData& GetData() const;

    /**
     * \brief Gives the light that comes from each direction, without the disk of the sun.
     * \return A cube map of linear colors, that can be more than 1.
     */
    [[nodiscard]] const GpuImage& GetEnvironmentMap() const;

private:
    GpuDevice& _device;

    GpuImage _environmentMap;

    GpuBuffer _irradiance;

    // None before the first update.
    std::optional<SkyData> _data{};
};
