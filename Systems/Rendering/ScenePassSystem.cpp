#include "ScenePassSystem.h"

#include "AssetStores/MaterialAsset.h"
#include "AssetStores/TextureStore.h"
#include "Components/Lights/DirectionalLight.h"
#include "Components/Lights/PointLight.h"
#include "Components/Projections.h"
#include "Components/RenderingComponents.h"
#include "Components/Transforms/ViewTransform.h"
#include "Components/Transforms/WorldTransform.h"
#include "Coordinates/Transform.h"
#include "Platform/Gpu/Framebuffer.h"
#include "Platform/Gpu/GpuCommands.h"
#include "RenderingComponents/RenderPasses.h"
#include "Shaders/GlslShaders/Common/Bindings.h"
#include "Shaders/GlslShaders/Common/SceneConstants.h"

#include <glm/gtc/color_space.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace {

using VE::Scene::MaxDirectionalLights;
using VE::Scene::MaxPointLights;

// The structures below have the layout of Lights.glsl (std140), in the same order.
struct DirectionalLightData {
    glm::vec3 Direction{};
    float Padding0{};
    glm::vec3 Ambient{};
    float Padding1{};
    glm::vec3 Diffuse{};
    float Padding2{};
    glm::vec3 Specular{};
    float Padding3{};
};

struct PointLightData {
    glm::vec3 Position{};
    float Constant{};
    glm::vec3 Ambient{};
    float Linear{};
    glm::vec3 Diffuse{};
    float Quadratic{};
    glm::vec3 Specular{};
    float Padding{};
};

struct LightsData {
    glm::mat4 LightSpaceMatrix{1.f};
    std::array<DirectionalLightData, MaxDirectionalLights> DirectionalLights{};
    std::array<PointLightData, MaxPointLights> PointLights{};
    int32_t DirectionalLightCount{};
    int32_t PointLightCount{};
    int32_t ShadowLightIndex{-1};
    int32_t Padding{};
};

static_assert(sizeof(DirectionalLightData) == 64 && sizeof(PointLightData) == 64, "A light must match its std140 layout in Lights.glsl");
static_assert(offsetof(LightsData, DirectionalLights) == 64 && offsetof(LightsData, PointLights) == 320 && offsetof(LightsData, DirectionalLightCount) == 1344,
              "LightsData must match its std140 layout in Lights.glsl");

void BindTextures(GpuCommands& commands, const MaterialAsset& material, const TextureStore& textures) {
    if (const auto* const textureDiffuse{textures.Get(material.TextureDiffuse)}) {
        textureDiffuse->Bind(commands, VE::Bindings::TextureDiffuseBinding);
    }
    if (const auto* const textureSpecular{textures.Get(material.TextureSpecular)}) {
        textureSpecular->Bind(commands, VE::Bindings::TextureSpecularBinding);
    }
}

// What the shaders add up: the color of a light is as a display shows it.
glm::vec3 ToLight(const glm::vec3 color, const float intensity) {
    return glm::convertSRGBToLinear(color) * intensity;
}

// The lights, as the view sees them. shadowLight: the directional light that fills the shadow map, or null.
LightsData FindLights(const entt::registry& registry, const Transform& viewTransform, const entt::entity shadowLight) {
    LightsData lights{};
    std::size_t pointCount{0};
    for (const auto [entity, light, worldTransform] : registry.view<const PointLight, const WorldTransform>().each()) {
        if (pointCount == MaxPointLights) {
            break;
        }
        lights.PointLights[pointCount++] = {.Position = viewTransform.Cumulate(worldTransform.Value).Position, .Constant = light.Constant,
                                            .Ambient = ToLight(light.Ambient, light.Intensity), .Linear = light.Linear,
                                            .Diffuse = ToLight(light.Diffuse, light.Intensity), .Quadratic = light.Quadratic,
                                            .Specular = ToLight(light.Specular, light.Intensity)};
    }
    std::size_t directionalCount{0};
    for (const auto [entity, light, worldTransform, lightViewTransform, projection] :
         registry.view<const DirectionalLight, const WorldTransform, const ViewTransform, const Projection>().each()) {
        if (directionalCount == MaxDirectionalLights) {
            break;
        }
        // It shines along its forward direction, turned by its rotation, as the view sees it.
        const auto viewDirection{viewTransform.Rotation * (worldTransform.Value.Rotation * glm::vec3{0.f, 0.f, -1.f})};
        lights.DirectionalLights[directionalCount] = {.Direction = viewDirection,
                                                     .Ambient = ToLight(light.Ambient, light.Intensity),
                                                     .Diffuse = ToLight(light.Diffuse, light.Intensity),
                                                     .Specular = ToLight(light.Specular, light.Intensity)};
        if (entity == shadowLight) {
            lights.LightSpaceMatrix = projection.Matrix * lightViewTransform.Value.ToMatrix();
            lights.ShadowLightIndex = static_cast<int32_t>(directionalCount);
        }
        ++directionalCount;
    }
    lights.PointLightCount = static_cast<int32_t>(pointCount);
    lights.DirectionalLightCount = static_cast<int32_t>(directionalCount);
    return lights;
}

void SetupLighting(const GpuBuffer& lightBuffer, const Transform& viewTransform, const GpuSampler shadowMapSampler, const RenderContext& context,
                   const entt::registry& registry) {
    // The shadow-casting light is the viewpoint of the target that fills the shadow map.
    entt::entity shadowLight{entt::null};
    const Framebuffer* shadowFramebuffer{};
    for (const auto [entity, renderTarget] : registry.view<const RenderTarget>().each()) {
        if (renderTarget.Layers.Contains(RenderLayer::ShadowCasters)) {
            shadowFramebuffer = context.Framebuffers.Get(renderTarget.Output);
            shadowLight = shadowFramebuffer ? renderTarget.Viewpoint : entt::null;
            break;
        }
    }
    const auto lights{FindLights(registry, viewTransform, shadowLight)};
    lightBuffer.Update(0, std::span{&lights, 1});

    auto& commands{context.Device.GetCommands()};
    if (shadowFramebuffer) {
        commands.BindTexture(VE::Bindings::ShadowMapBinding, shadowFramebuffer->GetDepthImage(), shadowMapSampler);
    } else {
        commands.UnbindTexture(VE::Bindings::ShadowMapBinding);
    }
}

}

ScenePassSystem::ScenePassSystem(GpuDevice& device)
    // The depth is compared when it is sampled, and the result filtered over 2x2 texels (free PCF). Outside the shadow map everything is
    // lit: the border is the far plane.
    : _shadowMapSampler{device.GetSampler({.MinFilter = TextureFilter::Linear,
                                           .MagFilter = TextureFilter::Linear,
                                           .WrapU = TextureWrap::ClampToBorder,
                                           .WrapV = TextureWrap::ClampToBorder,
                                           .Border = TextureBorder::OpaqueWhite,
                                           .Compare = true})},
      _lightBuffer{device, GpuBufferUsage::Uniform} {
    // No lights, until a lit pass finds them.
    constexpr LightsData noLights{};
    _lightBuffer.SetData(std::span{&noLights, 1});
}

void ScenePassSystem::Update(const entt::registry& registry, RenderContext& context) const {
    auto& commands{context.Device.GetCommands()};
    RenderPasses::ForEach(registry, context, RenderLayer::SceneMeshes, [&](const entt::entity entity, const RenderTarget& target, const Transform& viewTransform, const glm::mat4& projectionMatrix) {
        RenderPasses::CullAndBind(registry, context, target, RenderLayer::SceneMeshes);
        commands.Use(context.Shaders.Scene);
        context.Camera.Set(viewTransform, projectionMatrix);
        if (registry.all_of<LitPassTag>(entity)) {
            SetupLighting(_lightBuffer, viewTransform, _shadowMapSampler, context, registry);
        }
        commands.BindUniformBuffer(VE::Bindings::LightsBinding, _lightBuffer);

        context.Scene.DrawBatches([&](const MaterialAsset& material) { BindTextures(commands, material, context.Assets.Textures); });
    });
}
