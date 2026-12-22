#pragma once

#include "Shaders/GlslShaders/Bindings.h"

#include <cstdint>

/// @brief What the shaders find at a number of Bindings.h.
enum class GpuBindingKind : uint8_t {
    StorageBuffer,
    UniformBuffer,
    /// @brief A texture of colors.
    Sampler,
    /// @brief A texture of depths, read with a comparison (sampler2DShadow).
    DepthSampler,
};

namespace VE::Bindings {

/// @brief How many numbers the storage buffers have: what a GPU must take in one stage of a pipeline.
constexpr uint32_t StorageBufferCount{FirstUniformBinding};

/// @brief How many numbers the buffers have, and the samplers after them.
constexpr uint32_t BufferCount{FirstSamplerBinding};

constexpr uint32_t SamplerCount{BindingCount - FirstSamplerBinding};

/// @brief The kind of a number: each kind has the numbers from its first one to the first one of the next.
[[nodiscard]] constexpr GpuBindingKind KindOf(uint32_t binding);

[[nodiscard]] constexpr bool IsSampler(uint32_t binding);

}

constexpr GpuBindingKind VE::Bindings::KindOf(const uint32_t binding) {
    if (binding < FirstUniformBinding) {
        return GpuBindingKind::StorageBuffer;
    }
    if (binding < FirstSamplerBinding) {
        return GpuBindingKind::UniformBuffer;
    }
    return binding < FirstDepthSamplerBinding ? GpuBindingKind::Sampler : GpuBindingKind::DepthSampler;
}

constexpr bool VE::Bindings::IsSampler(const uint32_t binding) {
    return binding >= FirstSamplerBinding;
}
