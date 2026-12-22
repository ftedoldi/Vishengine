#pragma once

#include <cstdint>

/// @brief What a texel of an image holds. The shaders read the ones of 8 bits a channel as numbers from 0 to 1.
enum class GpuFormat : uint8_t {
    R8,
    RG8,
    RGBA8,
    /// @brief RGBA8 in the order of the images of a window.
    BGRA8,
    /// @brief One unsigned integer of 32 bits.
    R32UInt,
    /// @brief A depth, as a float of 32 bits.
    Depth32,
};

namespace VE::Formats {

[[nodiscard]] constexpr bool IsDepth(GpuFormat format);

/// @brief Whether the shaders read and write its texels as integers, which are not filtered.
[[nodiscard]] constexpr bool IsUnsignedInteger(GpuFormat format);

}

constexpr bool VE::Formats::IsDepth(const GpuFormat format) {
    return format == GpuFormat::Depth32;
}

constexpr bool VE::Formats::IsUnsignedInteger(const GpuFormat format) {
    return format == GpuFormat::R32UInt;
}
