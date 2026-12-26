#include "FogBuffer.h"

#include "Platform/Gpu/GpuCommands.h"
#include "Resources/FogSettings.h"
#include "Shaders/GlslShaders/Common/Bindings.h"

#include <cstddef>
#include <span>

namespace {

// The block Fog of Fog.glsl (std140).
struct FogData {
    float Density{};
    float Height{};
    float HeightFalloff{};
    float Padding{};
};

static_assert(offsetof(FogData, Height) == 4 && offsetof(FogData, HeightFalloff) == 8);

}

FogBuffer::FogBuffer(GpuDevice& device) : _device{device}, _buffer{device, GpuBufferUsage::Uniform, sizeof(FogData)} {}

void FogBuffer::Set(const entt::registry& registry) {
    const auto* const settings{registry.ctx().find<const FogSettings>()};
    const FogData fog{settings ? FogData{.Density = settings->Density, .Height = settings->Height, .HeightFalloff = settings->HeightFalloff} : FogData{}};
    _buffer.Update(0, std::span{&fog, 1});
    _device.GetCommands().BindUniformBuffer(VE::Bindings::FogBinding, _buffer);
}
