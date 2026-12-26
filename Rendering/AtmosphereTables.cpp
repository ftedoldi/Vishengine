#include "AtmosphereTables.h"

#include "Platform/Gpu/GpuCommands.h"
#include "Platform/Gpu/GpuFormat.h"
#include "Shaders/GlslShaders/Common/Bindings.h"
#include "Shaders/GlslShaders/Common/ComputeGroups.h"
#include "Shaders/GlslShaders/Sky/AtmosphereConstants.h"

#include <cstdint>

namespace {

GpuImageSpec SpecOf(const uint32_t width, const uint32_t height) {
    return {.Width = width, .Height = height, .Format = GpuFormat::RGBA16Float, .Usage = GpuImageUsage::Sampled | GpuImageUsage::Storage};
}

// The first two tables are of the air alone, wherever the sun is.
bool IsSameAir(const SkyData& first, const SkyData& second) {
    return first.Haze == second.Haze && first.GroundAlbedo == second.GroundAlbedo;
}

}

AtmosphereTables::AtmosphereTables(GpuDevice& device)
    : _device{device},
      _sampler{device.GetSampler({})},
      _transmittance{device, SpecOf(VE::Atmosphere::TransmittanceWidth, VE::Atmosphere::TransmittanceHeight)},
      _multipleScattering{device, SpecOf(VE::Atmosphere::MultipleScatteringWidth, VE::Atmosphere::MultipleScatteringHeight)},
      _skyView{device, SpecOf(VE::Atmosphere::SkyViewWidth, VE::Atmosphere::SkyViewHeight)} {}

void AtmosphereTables::Update(const SkyData& sky, const PipelineSet& pipelines) {
    auto& commands{_device.GetCommands()};
    const bool isSameAir{_sky && IsSameAir(*_sky, sky)};
    if (!isSameAir) {
        _write(_transmittance, pipelines.WriteTransmittance, sky);
    }
    commands.BindTexture(VE::Bindings::TransmittanceBinding, _transmittance, _sampler);
    if (!isSameAir) {
        _write(_multipleScattering, pipelines.WriteMultipleScattering, sky);
    }
    // It is for a sun that gives an irradiance of 1: only where the sun is matters.
    if (!isSameAir || _sky->ToSun.y != sky.ToSun.y) {
        commands.BindTexture(VE::Bindings::MultipleScatteringBinding, _multipleScattering, _sampler);
        _write(_skyView, pipelines.WriteSkyView, sky);
    }
    _sky = sky;
}

void AtmosphereTables::Bind() const {
    auto& commands{_device.GetCommands()};
    commands.BindTexture(VE::Bindings::TransmittanceBinding, _transmittance, _sampler);
    commands.BindTexture(VE::Bindings::SkyViewBinding, _skyView, _sampler);
}

void AtmosphereTables::_write(const GpuImage& table, const GpuPipeline& pipeline, const SkyData& sky) const {
    auto& commands{_device.GetCommands()};
    commands.Use(pipeline);
    commands.SetPushConstants(sky);
    commands.BindStorageImage(VE::Bindings::SkyTableLevelBinding, table);
    commands.Dispatch(table.GetWidth() / VE::Compute::ImageGroupSize, table.GetHeight() / VE::Compute::ImageGroupSize);
}
