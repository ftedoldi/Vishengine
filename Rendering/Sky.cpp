#include "Sky.h"

#include "Platform/Gpu/GpuCommands.h"
#include "Platform/Gpu/GpuFormat.h"
#include "Platform/Gpu/GpuSampler.h"
#include "Shaders/GlslShaders/Common/Bindings.h"
#include "Shaders/GlslShaders/Common/ComputeGroups.h"
#include "Shaders/GlslShaders/Sky/EnvironmentConstants.h"

#include <glm/glm.hpp>
#include <glm/gtc/color_space.hpp>

#include <cstdint>

namespace {

constexpr uint32_t CubeSides{6};

SkyData MakeData(const SkySettings& settings) {
    return {.Color = glm::convertSRGBToLinear(settings.Color)};
}

}

Sky::Sky(GpuDevice& device)
    : _device{device},
      _environmentMap{device, {.Width = VE::Environment::MapSize,
                               .Height = VE::Environment::MapSize,
                               .Format = GpuFormat::RGBA16Float,
                               .Usage = GpuImageUsage::Sampled | GpuImageUsage::Storage,
                               .IsCube = true}},
      _irradiance{device, GpuBufferUsage::Storage | GpuBufferUsage::Uniform, VE::Environment::CoefficientCount * sizeof(glm::vec4)} {}

void Sky::Update(const SkySettings& settings, const PipelineSet& pipelines) {
    const SkyData data{MakeData(settings)};
    if (_data == data) {
        return;
    }
    _data = data;
    auto& commands{_device.GetCommands()};
    commands.Use(pipelines.WriteEnvironmentMap);
    commands.SetPushConstants(data);
    commands.BindStorageImage(VE::Bindings::EnvironmentMapLevelBinding, _environmentMap);
    constexpr uint32_t groups{VE::Environment::MapSize / VE::Compute::ImageGroupSize};
    commands.Dispatch(groups, groups, CubeSides);

    commands.Use(pipelines.ProjectIrradiance);
    commands.BindTexture(VE::Bindings::EnvironmentMapBinding, _environmentMap, _device.GetSampler({.MinFilter = TextureFilter::Nearest, .MagFilter = TextureFilter::Nearest}));
    commands.BindStorageBuffer(VE::Bindings::IrradianceCoefficientBinding, _irradiance);
    commands.Dispatch(1);
}

void Sky::BindIrradiance() const {
    _device.GetCommands().BindUniformBuffer(VE::Bindings::IrradianceBinding, _irradiance);
}

const SkyData& Sky::GetData() const {
    static constexpr SkyData none{};
    return _data ? *_data : none;
}

const GpuImage& Sky::GetEnvironmentMap() const {
    return _environmentMap;
}
