#pragma once

#include <cstdint>

/**
 * \brief What a texel of an image holds. The shaders read the ones of 8 bits a channel as numbers from 0 to 1.
 */
enum class GpuFormat : uint8_t {
    R8,
    RG8,
    RGBA8,

    /**
     * \brief As RGBA8, but the colors are encoded as displays want them (sRGB): the shaders read them as linear numbers.
     *  The alpha is not encoded.
     */
    RGBA8Srgb,

    /**
     * \brief As RGBA8, in the order that the images of a window can have.
     */
    BGRA8,

    /**
     * \brief Three channels of 10 bits, as numbers from 0 to 1, and 2 bits of alpha: directions.
     */
    RGB10A2,

    /**
     * \brief Four floats of 16 bits: colors that can be more than 1.
     */
    RGBA16Float,

    /**
     * \brief One float of 16 bits.
     */
    R16Float,

    /**
     * \brief One float of 32 bits, that a compute shader can write.
     */
    R32Float,

    /**
     * \brief One unsigned integer of 32 bits.
     */
    R32UInt,

    /**
     * \brief A depth, as a float of 32 bits.
     */
    Depth32,
};

namespace VE::Formats {

/**
 * \brief Tells whether the images of a format hold depths.
 * \param format The format to ask about.
 * \return Whether the texels are depths.
 */
[[nodiscard]] constexpr bool IsDepth(GpuFormat format);

/**
 * \brief Tells whether the shaders read and write the texels of a format as integers, which are not filtered.
 * \param format The format to ask about.
 * \return Whether the texels are unsigned integers.
 */
[[nodiscard]] constexpr bool IsUnsignedInteger(GpuFormat format);

}

constexpr bool VE::Formats::IsDepth(const GpuFormat format) {
    return format == GpuFormat::Depth32;
}

constexpr bool VE::Formats::IsUnsignedInteger(const GpuFormat format) {
    return format == GpuFormat::R32UInt;
}
