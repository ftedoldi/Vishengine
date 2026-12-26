#pragma once

#include "Shaders/GlslShaders/Common/Bindings.h"

#include <cstdint>

/**
 * \brief What the shaders find at a number of Bindings.h.
 */
enum class GpuBindingKind : uint8_t {
    StorageBuffer,
    UniformBuffer,

    /**
     * \brief A texture of colors.
     */
    Sampler,

    /**
     * \brief A texture with six sides, read by direction (samplerCube).
     */
    CubeSampler,

    /**
     * \brief A texture of depths, read with a comparison (sampler2DShadow).
     */
    DepthSampler,

    /**
     * \brief One level of an image, which a compute shader writes (image2D, imageCube).
     */
    StorageImage,
};

namespace VE::Bindings {

/**
 * \brief How many numbers the storage buffers have. A GPU must take as many of them in one stage of a pipeline.
 */
constexpr uint32_t StorageBufferCount{FirstUniformBinding};

/**
 * \brief How many numbers the buffers have, of storage and uniform. The samplers have the ones after them.
 */
constexpr uint32_t BufferCount{FirstSamplerBinding};

constexpr uint32_t SamplerCount{FirstStorageImageBinding - FirstSamplerBinding};

constexpr uint32_t StorageImageCount{BindingCount - FirstStorageImageBinding};

/**
 * \brief Tells what the shaders find at a number.
 * \param binding A number of Bindings.h.
 * \return The kind of the resource.
 */
[[nodiscard]] constexpr GpuBindingKind KindOf(uint32_t binding);

/**
 * \brief Tells whether the shaders find a texture at a number.
 * \param binding A number of Bindings.h.
 * \return Whether the number is of a sampler: of colors, of a cube map or of depths.
 */
[[nodiscard]] constexpr bool IsSampler(uint32_t binding);

}

constexpr GpuBindingKind VE::Bindings::KindOf(const uint32_t binding) {
    if (binding < FirstUniformBinding) {
        return GpuBindingKind::StorageBuffer;
    }
    if (binding < FirstSamplerBinding) {
        return GpuBindingKind::UniformBuffer;
    }
    if (binding < FirstCubeSamplerBinding) {
        return GpuBindingKind::Sampler;
    }
    if (binding < FirstDepthSamplerBinding) {
        return GpuBindingKind::CubeSampler;
    }
    return binding < FirstStorageImageBinding ? GpuBindingKind::DepthSampler : GpuBindingKind::StorageImage;
}

constexpr bool VE::Bindings::IsSampler(const uint32_t binding) {
    return binding >= FirstSamplerBinding && binding < FirstStorageImageBinding;
}
