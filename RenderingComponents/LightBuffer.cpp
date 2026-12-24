#include "LightBuffer.h"

#include "Components/Lights/ShadowCascade.h"
#include "Components/Projections.h"
#include "Components/RenderingComponents.h"
#include "Components/Transforms/ViewTransform.h"
#include "Platform/Gpu/Framebuffer.h"
#include "Platform/Gpu/GpuCommands.h"
#include "Platform/Gpu/GpuImage.h"
#include "RenderingComponents/SceneLights.h"
#include "Shaders/GlslShaders/Common/Bindings.h"
#include "Shaders/GlslShaders/Common/SceneConstants.h"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <array>
#include <cstdint>
#include <span>

namespace {

using VE::Scene::ShadowCascadeCount;

struct ShadowMaps {
    VE::Scene::CastShadows Shadows{};

    // Null for the ones that are not there.
    std::array<const GpuImage*, ShadowCascadeCount> Images{};
};

// From the clip space of a shadow map to where it is read: from 0 to 1, and its rows go down.
glm::mat4 FromClipToMap() {
    return glm::translate(glm::mat4{1.f}, glm::vec3{0.5f, 0.5f, 0.f}) * glm::scale(glm::mat4{1.f}, glm::vec3{0.5f, -0.5f, 1.f});
}

ShadowMaps FindShadowMaps(const entt::registry& registry, const FramebufferStore& framebuffers) {
    ShadowMaps maps{};
    auto& [light, matrices, texelSizes]{maps.Shadows};
    for (const auto [entity, cascade, target, viewTransform, projection] :
         registry.view<const ShadowCascade, const RenderTarget, const ViewTransform, const Projection>().each()) {
        if (const auto* const framebuffer{framebuffers.Get(target.Output)}) {
            light = cascade.Light;
            maps.Images[cascade.Index] = &framebuffer->GetDepthImage();
            matrices[cascade.Index] = FromClipToMap() * projection.Matrix * viewTransform.Value.ToMatrix();
            // The map is two units wide in clip space.
            texelSizes[static_cast<glm::length_t>(cascade.Index)] = 2.f / (projection.Matrix[0][0] * static_cast<float>(framebuffer->GetSize().x));
        }
    }
    // A light without one of them casts no shadows.
    if (std::ranges::contains(maps.Images, nullptr)) {
        light = entt::null;
    }
    return maps;
}

}

LightBuffer::LightBuffer(GpuDevice& device)
    : _device{device},
      // The depth is compared when it is sampled, and the result filtered over 2x2 texels (free PCF). Outside the maps everything is lit: the
      // border is the far plane.
      _shadowMapSampler{device.GetSampler({.MinFilter = TextureFilter::Linear,
                                           .MagFilter = TextureFilter::Linear,
                                           .WrapU = TextureWrap::ClampToBorder,
                                           .WrapV = TextureWrap::ClampToBorder,
                                           .Border = TextureBorder::OpaqueWhite,
                                           .Compare = true})},
      _buffer{device, GpuBufferUsage::Uniform, sizeof(VE::Scene::LightsData)} {}

void LightBuffer::Set(const entt::registry& registry, const FramebufferStore& framebuffers, const Transform& viewTransform) {
    const auto maps{FindShadowMaps(registry, framebuffers)};
    const auto lights{VE::Scene::FindLights(registry, viewTransform, maps.Shadows)};
    _buffer.Update(0, std::span{&lights, 1});

    auto& commands{_device.GetCommands()};
    commands.BindUniformBuffer(VE::Bindings::LightsBinding, _buffer);
    for (uint32_t cascade{0}; cascade < ShadowCascadeCount; ++cascade) {
        const auto binding{static_cast<uint32_t>(VE::Bindings::ShadowMapBinding) + cascade};
        if (const auto* const image{maps.Images[cascade]}) {
            commands.BindTexture(binding, *image, _shadowMapSampler);
        } else {
            commands.UnbindTexture(binding);
        }
    }
}
