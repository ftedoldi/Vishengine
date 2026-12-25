#pragma once

#include "Platform/Gpu/GpuFormat.h"

/**
 * \brief The formats of what the scene is drawn on. The framebuffers and the pipelines that draw on them must have the
 *  same.
 */
namespace VE::RenderFormats {

/**
 * \brief The format of the images that are shown, whose colors are encoded for the display.
 */
constexpr GpuFormat Color{GpuFormat::RGBA8};

/**
 * \brief The format of the color of a scene before the tone mapping: the light that reaches the view, linear and as
 *  bright as it is (HDR).
 */
constexpr GpuFormat HdrColor{GpuFormat::RGBA16Float};

/**
 * \brief The format of how much the blended surfaces of a pixel count, all together.
 */
constexpr GpuFormat Weight{GpuFormat::R16Float};

constexpr GpuFormat Depth{GpuFormat::Depth32};

/**
 * \brief The format of where the surfaces of a scene face: see Scene/NormalEncoding.glsl.
 */
constexpr GpuFormat Normal{GpuFormat::RGB10A2};

/**
 * \brief The format of what tells which instance is in a pixel: its index plus one, 0 for none.
 */
constexpr GpuFormat Identifier{GpuFormat::R32UInt};

}
