#include "ScenePassSystem.h"

#include "Components/Lights/DirectionalLight.h"
#include "Components/Lights/PointLight.h"
#include "Components/Projections.h"
#include "Components/RenderingComponents.h"
#include "Components/Transforms/ViewTransform.h"
#include "Components/Transforms/WorldTransform.h"
#include "Platform/Framebuffer.h"
#include "RenderingComponents/RenderPasses.h"
#include "Shaders/Shader.h"

#include <glad/gl.h>

#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>

namespace {

// The units of the samplers of fragment.glsl.
constexpr int DiffuseTextureUnit{0};
constexpr int SpecularTextureUnit{1};
constexpr int ShadowTextureUnit{8};

// See Lights.glsl.
constexpr GLuint LightsBinding{2};

// The sizes of the arrays of lights in Lights.glsl (MAX_DIR_LIGHTS, MAX_POINT_LIGHTS).
constexpr std::size_t MaxDirectionalLights{4};
constexpr std::size_t MaxPointLights{16};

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

void BindTextures(const MaterialAsset& material, const TextureStore& textures) {
    if (const auto* const textureDiffuse{textures.Get(material.TextureDiffuse)}) {
        textureDiffuse->BindTexture(DiffuseTextureUnit);
    }
    if (const auto* const textureSpecular{textures.Get(material.TextureSpecular)}) {
        textureSpecular->BindTexture(SpecularTextureUnit);
    }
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
                                            .Ambient = light.Ambient, .Linear = light.Linear,
                                            .Diffuse = light.Diffuse, .Quadratic = light.Quadratic,
                                            .Specular = light.Specular};
    }
    std::size_t directionalCount{0};
    for (const auto [entity, light, worldTransform, lightViewTransform, projection] :
         registry.view<const DirectionalLight, const WorldTransform, const ViewTransform, const Projection>().each()) {
        if (directionalCount == MaxDirectionalLights) {
            break;
        }
        // It shines along its forward direction, turned by its rotation, as the view sees it.
        const auto viewDirection{viewTransform.Rotation * (worldTransform.Value.Rotation * glm::vec3{0.f, 0.f, -1.f})};
        lights.DirectionalLights[directionalCount] = {.Direction = viewDirection, .Ambient = light.Ambient, .Diffuse = light.Diffuse, .Specular = light.Specular};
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

void SetupLighting(const GlBuffer& lightBuffer, const Transform& viewTransform, const uint32_t shadowMapSampler, const uint32_t noShadowTexture,
                   const RenderContext& context, const entt::registry& registry) {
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
    glNamedBufferSubData(lightBuffer.GetId(), 0, sizeof(lights), &lights);

    // The sampler2DShadow must always be bound to a depth texture with comparison enabled, even when unused.
    glBindTextureUnit(ShadowTextureUnit, shadowFramebuffer ? shadowFramebuffer->GetDepthAttachmentID() : noShadowTexture);
    glBindSampler(ShadowTextureUnit, shadowMapSampler);
}

}

ScenePassSystem::ScenePassSystem() {
    // Sampler used to read the shadow map in the lit pass. Keeping these states on a sampler object (instead of the
    // depth texture itself) lets the same texture still be displayed as a plain depth image, e.g. in a debug view.
    glCreateSamplers(1, &_shadowMapSampler);
    // Hardware depth comparison: sampling returns the lit fraction, bilinearly filtered over 2x2 texels (free PCF).
    glSamplerParameteri(_shadowMapSampler, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE);
    glSamplerParameteri(_shadowMapSampler, GL_TEXTURE_COMPARE_FUNC, GL_LEQUAL);
    glSamplerParameteri(_shadowMapSampler, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glSamplerParameteri(_shadowMapSampler, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    // Outside the shadow map everything is lit: the border depth is the far plane, and PCF taps no longer wrap around.
    glSamplerParameteri(_shadowMapSampler, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
    glSamplerParameteri(_shadowMapSampler, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);
    constexpr std::array borderDepth{1.f, 1.f, 1.f, 1.f};
    glSamplerParameterfv(_shadowMapSampler, GL_TEXTURE_BORDER_COLOR, borderDepth.data());

    glCreateTextures(GL_TEXTURE_2D, 1, &_noShadowTexture);
    glTextureStorage2D(_noShadowTexture, 1, GL_DEPTH_COMPONENT32F, 1, 1);

    // No lights, until a lit pass finds them.
    const LightsData noLights{};
    glNamedBufferStorage(_lightBuffer.GetId(), sizeof(noLights), &noLights, GL_DYNAMIC_STORAGE_BIT);
}

ScenePassSystem::~ScenePassSystem() {
    glDeleteSamplers(1, &_shadowMapSampler);
    glDeleteTextures(1, &_noShadowTexture);
}

void ScenePassSystem::Update(const entt::registry& registry, RenderContext& context) const {
    RenderPasses::ForEach(registry, context, RenderLayer::SceneMeshes, [&](const entt::entity entity, const RenderTarget& target, const Transform& viewTransform, const glm::mat4& projectionMatrix) {
        RenderPasses::CullAndBind(registry, context, target, RenderLayer::SceneMeshes);
        context.Shaders.Scene.UseProgram();
        context.Camera.Set(viewTransform, projectionMatrix);
        if (registry.all_of<LitPassTag>(entity)) {
            SetupLighting(_lightBuffer, viewTransform, _shadowMapSampler, _noShadowTexture, context, registry);
        }
        glBindBufferBase(GL_UNIFORM_BUFFER, LightsBinding, _lightBuffer.GetId());

        for (const auto& batch : context.Scene.GetBatches()) {
            // Not null: GpuScene makes no batch for a material that has been released.
            const auto* const material{context.Assets.Materials.Get(batch.Material)};
            assert(material);
            BindTextures(*material, context.Assets.Textures);
            GpuScene::DrawCommands(batch.FirstCommand, batch.CommandCount, material->IsTwoSided);
        }
        glBindVertexArray(0);
    });
}
