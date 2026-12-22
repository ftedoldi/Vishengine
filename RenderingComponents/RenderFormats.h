#pragma once

#include "Platform/Gpu/GpuFormat.h"

/// @brief The formats of what the scene is drawn on. The framebuffers and the pipelines that draw on them must have the same.
namespace VE::RenderFormats {

constexpr GpuFormat Color{GpuFormat::RGBA8};

constexpr GpuFormat Depth{GpuFormat::Depth32};

/// @brief What the picker writes: the number of an instance, 0 for none.
constexpr GpuFormat Identifier{GpuFormat::R32UInt};

}
