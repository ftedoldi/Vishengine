#pragma once

#include "Platform/Gpu/GpuFormat.h"

/**
 * \brief The formats of what the scene is drawn on. The framebuffers and the pipelines that draw on them must have the
 *  same.
 */
namespace VE::RenderFormats {

constexpr GpuFormat Color{GpuFormat::RGBA8};

constexpr GpuFormat Depth{GpuFormat::Depth32};

/**
 * \brief The format of what tells which instance is in a pixel: its index plus one, 0 for none.
 */
constexpr GpuFormat Identifier{GpuFormat::R32UInt};

}
