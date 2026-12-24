#include "ScenePassSystem.h"

#include "AssetStores/MaterialAsset.h"
#include "AssetStores/TextureStore.h"
#include "Components/Lights/DirectionalLight.h"
#include "Components/Lights/LightCone.h"
#include "Components/Lights/PointLight.h"
#include "Components/Lights/ShadowCascade.h"
#include "Components/Projections.h"
#include "Components/RenderingComponents.h"
#include "Components/Transforms/ViewTransform.h"
#include "Components/Transforms/WorldTransform.h"
#include "Coordinates/Transform.h"
#include "Platform/Gpu/Framebuffer.h"
#include "Platform/Gpu/GpuCommands.h"
#include "RenderingComponents/RenderPasses.h"
#include "RenderingComponents/SceneTarget.h"
#include "Shaders/GlslShaders/Common/Bindings.h"
#include "Shaders/GlslShaders/Common/SceneConstants.h"

#include <glm/gtc/color_space.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>

namespace {

using VE::Scene::MaxDirectionalLights;
using VE::Scene::MaxPointLights;
using VE::Scene::ShadowCascadeCount;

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
    float ConeSharpness{1.f};
    glm::vec3 Direction{};
    float ConeCosine{-1.f};
};

struct LightsData {
    std::array<glm::mat4, ShadowCascadeCount> ShadowMatrices{};
    std::array<DirectionalLightData, MaxDirectionalLights> DirectionalLights{};
    std::array<PointLightData, MaxPointLights> PointLights{};
    glm::vec4 ShadowTexelSizes{};
    int32_t DirectionalLightCount{};
    int32_t PointLightCount{};
    int32_t ShadowLightIndex{-1};
    int32_t Padding{};
};

static_assert(sizeof(DirectionalLightData) == 64 && sizeof(PointLightData) == 80, "A light must match its std140 layout in Lights.glsl");
static_assert(offsetof(LightsData, DirectionalLights) == 256 && offsetof(LightsData, PointLights) == 512 &&
                  offsetof(LightsData, ShadowTexelSizes) == 1792 && offsetof(LightsData, DirectionalLightCount) == 1808,
              "LightsData must match its std140 layout in Lights.glsl");

// The shadow maps of the light that casts the shadows.
struct ShadowMaps {
    entt::entity Light{entt::null};
    // Null for the ones that are not there.
    std::array<const GpuImage*, ShadowCascadeCount> Images{};
    std::array<glm::mat4, ShadowCascadeCount> Matrices{};
    glm::vec4 TexelSizes{};

    // A light without one of them casts no shadows.
    [[nodiscard]] bool AreComplete() const { return !std::ranges::contains(Images, nullptr); }
};

// From the clip space of a shadow map to where it is read: from 0 to 1, and its rows go down.
glm::mat4 FromClipToMap() {
    return glm::translate(glm::mat4{1.f}, glm::vec3{0.5f, 0.5f, 0.f}) * glm::scale(glm::mat4{1.f}, glm::vec3{0.5f, -0.5f, 1.f});
}

ShadowMaps FindShadowMaps(const entt::registry& registry, const RenderContext& context) {
    ShadowMaps maps{};
    for (const auto [entity, cascade, target, viewTransform, projection] :
         registry.view<const ShadowCascade, const RenderTarget, const ViewTransform, const Projection>().each()) {
        if (const auto* const framebuffer{context.Framebuffers.Get(target.Output)}) {
            maps.Light = cascade.Light;
            maps.Images[cascade.Index] = &framebuffer->GetDepthImage();
            maps.Matrices[cascade.Index] = FromClipToMap() * projection.Matrix * viewTransform.Value.ToMatrix();
            // The map is two units wide in clip space.
            maps.TexelSizes[static_cast<glm::length_t>(cascade.Index)] = 2.f / (projection.Matrix[0][0] * static_cast<float>(framebuffer->GetSize().x));
        }
    }
    return maps;
}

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

// Where a light with the rotation of its entity shines, as the view sees it: along its -Z.
glm::vec3 FindDirection(const Transform& viewTransform, const Transform& light) {
    return viewTransform.Rotation * (light.Rotation * glm::vec3{0.f, 0.f, -1.f});
}

void LimitToCone(PointLightData& light, const LightCone& cone, const glm::vec3 direction) {
    const auto innerCosine{std::cos(glm::radians(cone.InnerAngle))};
    light.Direction = direction;
    light.ConeCosine = std::cos(glm::radians(cone.OuterAngle));
    // The two angles can be nearly the same: the border is sharp then.
    light.ConeSharpness = 1.f / std::max(innerCosine - light.ConeCosine, 1e-4f);
}

// The lights, as the view sees them.
LightsData FindLights(const entt::registry& registry, const Transform& viewTransform, const ShadowMaps& shadowMaps) {
    LightsData lights{.ShadowMatrices = shadowMaps.Matrices, .ShadowTexelSizes = shadowMaps.TexelSizes};
    std::size_t pointCount{0};
    for (const auto [entity, light, worldTransform] : registry.view<const PointLight, const WorldTransform>().each()) {
        if (pointCount == MaxPointLights) {
            break;
        }
        auto& pointLight{lights.PointLights[pointCount++]};
        pointLight = {.Position = viewTransform.TransformPosition(worldTransform.Value.Position), .Constant = light.Constant,
                      .Ambient = ToLight(light.Ambient, light.Intensity), .Linear = light.Linear,
                      .Diffuse = ToLight(light.Diffuse, light.Intensity), .Quadratic = light.Quadratic,
                      .Specular = ToLight(light.Specular, light.Intensity)};
        if (const auto* const cone{registry.try_get<const LightCone>(entity)}) {
            LimitToCone(pointLight, *cone, FindDirection(viewTransform, worldTransform.Value));
        }
    }
    const auto directionalLights{registry.view<const DirectionalLight, const WorldTransform>()};
    std::size_t directionalCount{0};
    const auto addDirectional{[&](const entt::entity entity) {
        const auto [light, worldTransform]{directionalLights.get(entity)};
        lights.DirectionalLights[directionalCount++] = {.Direction = FindDirection(viewTransform, worldTransform.Value),
                                                        .Ambient = ToLight(light.Ambient, light.Intensity),
                                                        .Diffuse = ToLight(light.Diffuse, light.Intensity),
                                                        .Specular = ToLight(light.Specular, light.Intensity)};
    }};
    // The one that casts the shadows first: when they are too many, it is not one of those that are left out.
    if (shadowMaps.AreComplete() && directionalLights.contains(shadowMaps.Light)) {
        lights.ShadowLightIndex = 0;
        addDirectional(shadowMaps.Light);
    }
    for (const auto entity : directionalLights) {
        if (directionalCount == MaxDirectionalLights) {
            break;
        }
        if (lights.ShadowLightIndex < 0 || entity != shadowMaps.Light) {
            addDirectional(entity);
        }
    }
    lights.PointLightCount = static_cast<int32_t>(pointCount);
    lights.DirectionalLightCount = static_cast<int32_t>(directionalCount);
    return lights;
}

void SetupLighting(const GpuBuffer& lightBuffer, const Transform& viewTransform, const GpuSampler shadowMapSampler, const RenderContext& context,
                   const entt::registry& registry) {
    const auto shadowMaps{FindShadowMaps(registry, context)};
    const auto lights{FindLights(registry, viewTransform, shadowMaps)};
    lightBuffer.Update(0, std::span{&lights, 1});

    auto& commands{context.Device.GetCommands()};
    for (uint32_t cascade{0}; cascade < ShadowCascadeCount; ++cascade) {
        const auto binding{static_cast<uint32_t>(VE::Bindings::ShadowMapBinding) + cascade};
        if (const auto* const image{shadowMaps.Images[cascade]}) {
            commands.BindTexture(binding, *image, shadowMapSampler);
        } else {
            commands.UnbindTexture(binding);
        }
    }
}

// What is blended, over the rest that is drawn already: see "Transparency" in Docs/Rendering.md.
void DrawBlended(const RenderContext& context, SceneTarget& target, const GpuSampler sampler) {
    auto& commands{context.Device.GetCommands()};
    target.BindBlended();
    commands.Use(context.Shaders.SceneBlended);
    context.Scene.DrawBatches(SurfaceKind::Blended, [&](const MaterialAsset& material) { BindTextures(commands, material, context.Assets.Textures); });

    // Without the depths: the pipeline has none.
    const std::array result{&target.GetLight()};
    commands.SetRenderTarget(result, nullptr);
    commands.BindTexture(VE::Bindings::BlendedLightBinding, target.GetBlendedLight(), sampler);
    commands.BindTexture(VE::Bindings::BlendedWeightBinding, target.GetBlendedWeight(), sampler);
    commands.Use(context.Shaders.BlendedLayers);
    commands.Draw(RenderPasses::FullScreenVertices);
    // The next view is drawn on them: they cannot be bound then.
    commands.UnbindTexture(VE::Bindings::BlendedLightBinding);
    commands.UnbindTexture(VE::Bindings::BlendedWeightBinding);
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
      _layerSampler{device.GetSampler({.MinFilter = TextureFilter::Nearest, .MagFilter = TextureFilter::Nearest})},
      _lightBuffer{device, GpuBufferUsage::Uniform} {
    // No lights, until a lit pass finds them.
    constexpr LightsData noLights{};
    _lightBuffer.SetData(std::span{&noLights, 1});
}

void ScenePassSystem::Update(const entt::registry& registry, RenderContext& context) const {
    auto& commands{context.Device.GetCommands()};
    RenderPasses::ForEach(registry, context, RenderLayer::SceneMeshes, [&](const entt::entity entity, const RenderTarget& target, const Transform& viewTransform, const glm::mat4& projectionMatrix) {
        RenderPasses::CullAndBind(registry, context, target, RenderLayer::SceneMeshes);
        // Not null: the pass is made only for a target that has it.
        auto& sceneTarget{context.Targets.Prepare(target.Output, *context.Framebuffers.Get(target.Output))};
        sceneTarget.Bind();
        context.Camera.Set(viewTransform, projectionMatrix);
        if (registry.all_of<LitPassTag>(entity)) {
            SetupLighting(_lightBuffer, viewTransform, _shadowMapSampler, context, registry);
        }
        commands.BindUniformBuffer(VE::Bindings::LightsBinding, _lightBuffer);

        const auto bindTextures{[&](const MaterialAsset& material) { BindTextures(commands, material, context.Assets.Textures); }};
        commands.Use(context.Shaders.Scene);
        context.Scene.DrawBatches(SurfaceKind::Solid, bindTextures);
        commands.Use(context.Shaders.SceneHoles);
        context.Scene.DrawBatches(SurfaceKind::WithHoles, bindTextures);
        if (context.Scene.Has(SurfaceKind::Blended)) {
            DrawBlended(context, sceneTarget, _layerSampler);
        }
    });
}
