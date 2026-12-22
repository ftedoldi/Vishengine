#pragma once

#include "Platform/Gpu/GpuFormat.h"

// The formats of what the scene is drawn on: the framebuffers have them, and the pipelines that draw on them are made for them.
namespace VE::RenderFormats {

constexpr GpuFormat Color{GpuFormat::RGBA8};

constexpr GpuFormat Depth{GpuFormat::Depth32};

// What the picker writes: the number of an instance, 0 for none.
constexpr GpuFormat Identifier{GpuFormat::R32UInt};

}
