#include "Sky.h"

#include "Platform/Gpu/GpuCommands.h"
#include "Platform/Gpu/GpuFormat.h"
#include "Platform/Gpu/GpuSampler.h"
#include "Rendering/RenderPasses.h"
#include "Shaders/GlslShaders/Common/Bindings.h"
#include "Shaders/GlslShaders/Common/ComputeGroups.h"
#include "Shaders/GlslShaders/Sky/AtmosphereConstants.h"
#include "Shaders/GlslShaders/Sky/EnvironmentConstants.h"
#include "Shaders/GlslShaders/Sky/SkyKinds.h"

#include <glm/vec4.hpp>

#include <cstdint>

namespace {

constexpr uint32_t CubeSides{6};

}

Sky::Sky(GpuDevice& device)
    : _device{device},
      _atmosphere{device},
      _environmentMap{device, {.Width = VE::Environment::MapSize,
                               .Height = VE::Environment::MapSize,
                               .Format = GpuFormat::RGBA16Float,
                               .Usage = GpuImageUsage::Sampled | GpuImageUsage::Storage,
                               .IsCube = true}},
      _irradiance{device, GpuBufferUsage::Storage | GpuBufferUsage::Uniform, VE::Environment::CoefficientCount * sizeof(glm::vec4)} {}

void Sky::Update(const SkyData& sky, const PipelineSet& pipelines) {
    if (_data == sky) {
        return;
    }
    _data = sky;
    if (sky.Kind == VE::SkyKinds::AtmosphereSky) {
        _atmosphere.Update(sky, pipelines);
    }
    _bindTables();
    auto& commands{_device.GetCommands()};
    commands.Use(pipelines.WriteEnvironmentMap);
    commands.SetPushConstants(sky);
    commands.BindStorageImage(VE::Bindings::EnvironmentMapLevelBinding, _environmentMap);
    constexpr uint32_t groups{VE::Environment::MapSize / VE::Compute::ImageGroupSize};
    commands.Dispatch(groups, groups, CubeSides);

    commands.Use(pipelines.ProjectIrradiance);
    commands.BindTexture(VE::Bindings::EnvironmentMapBinding, _environmentMap, _device.GetSampler({.MinFilter = TextureFilter::Nearest, .MagFilter = TextureFilter::Nearest}));
    commands.BindStorageBuffer(VE::Bindings::IrradianceCoefficientBinding, _irradiance);
    commands.Dispatch(1);
}

void Sky::BindLight() const {
    auto& commands{_device.GetCommands()};
    commands.BindTexture(VE::Bindings::EnvironmentMapBinding, _environmentMap, _device.GetSampler({}));
    commands.BindUniformBuffer(VE::Bindings::IrradianceBinding, _irradiance);
}

void Sky::Draw(const PipelineSet& pipelines) const {
    if (!_data) {
        return;
    }
    _bindTables();
    auto& commands{_device.GetCommands()};
    commands.Use(pipelines.Sky);
    commands.SetPushConstants(*_data);
    commands.Draw(RenderPasses::FullScreenVertices);
    if (_data->Kind == VE::SkyKinds::AtmosphereSky) {
        commands.Use(pipelines.Sun);
        commands.SetPushConstants(*_data);
        commands.Draw(3 * VE::Atmosphere::SunSliceCount);
    }
}

const GpuImage& Sky::GetEnvironmentMap() const {
    return _environmentMap;
}

void Sky::_bindTables() const {
    if (_data->Kind == VE::SkyKinds::AtmosphereSky) {
        _atmosphere.Bind();
    }
}
