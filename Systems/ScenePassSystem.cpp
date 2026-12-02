#include "ScenePassSystem.h"

#include "Components/Lights/DirectionalLight.h"
#include "Components/Lights/PointLight.h"
#include "Components/Projections.h"
#include "Components/RenderingComponents.h"
#include "Components/Transforms/ViewTransform.h"
#include "Components/Transforms/WorldTransform.h"
#include "Coordinates/CoordinateUtils.h"
#include "Platform/Framebuffer.h"
#include "RenderingComponents/RenderPasses.h"
#include "Shaders/Shader.h"

#include <glad/gl.h>

#include <array>
#include <cassert>
#include <string>

namespace {

constexpr int DiffuseTextureUnit{0};
constexpr int SpecularTextureUnit{1};

void BindMaterial(const Shader* const shader, const MaterialAsset& material, const TextureStore& textures) {
    shader->SetUniformVec4("DiffuseColor", material.ColorDiffuse);
    shader->SetUniformVec3("SpecularColor", material.ColorSpecular);
    const auto* const textureDiffuse{textures.Get(material.TextureDiffuse)};
    const auto* const textureSpecular{textures.Get(material.TextureSpecular)};
    shader->SetBool("HasTextureDiffuse", textureDiffuse != nullptr);
    shader->SetBool("HasTextureSpecular", textureSpecular != nullptr);
    if (textureDiffuse) {
        textureDiffuse->BindTexture(DiffuseTextureUnit);
    }
    if (textureSpecular) {
        textureSpecular->BindTexture(SpecularTextureUnit);
    }
}

void SetupLighting(const Shader* const shader, const Transform& viewTransform, const uint32_t shadowMapSampler, const uint32_t noShadowTexture,
                   const RenderContext& context, entt::registry& registry) {
    constexpr int maxPointLights{16};
    int pointLightCount{0};
    const auto pointView{registry.view<const PointLight, const WorldTransform>()};
    pointView.each([shader, &pointLightCount, &viewTransform](const PointLight& pointLight, const WorldTransform& lightWorldTransform) {
        if (pointLightCount >= maxPointLights) {
            return;
        }
        const std::string p{"pointLights[" + std::to_string(pointLightCount) + "]."};
        shader->SetUniformVec3(p + "Position", viewTransform.Cumulate(lightWorldTransform.Value).Position);
        shader->SetUniformVec3(p + "Diffuse", pointLight.Diffuse);
        shader->SetUniformVec3(p + "Ambient", pointLight.Ambient);
        shader->SetUniformVec3(p + "Specular", pointLight.Specular);
        shader->SetUniformFloat(p + "Constant", pointLight.Constant);
        shader->SetUniformFloat(p + "Linear", pointLight.Linear);
        shader->SetUniformFloat(p + "Quadratic", pointLight.Quadratic);
        ++pointLightCount;
    });
    shader->SetUniformInt("NumPointLights", pointLightCount);

    // The shadow-casting light is the viewpoint of the target that fills the shadow map.
    entt::entity shadowLightEntity{entt::null};
    const Framebuffer* shadowFramebuffer{};
    for (const auto [entity, renderTarget] : registry.view<const RenderTarget>().each()) {
        if (renderTarget.Layers.Contains(RenderLayer::ShadowCasters)) {
            shadowLightEntity = renderTarget.Viewpoint;
            shadowFramebuffer = context.Framebuffers.Get(renderTarget.Output);
            break;
        }
    }

    constexpr int maxDirLights{4};
    int dirLightCount{0};
    glm::mat4 shadowLightSpaceMatrix{1.f};
    int shadowLightIndex{-1};
    const auto dirView{registry.view<const DirectionalLight, const WorldTransform, const ViewTransform, const Projection>()};
    dirView.each([shader, &dirLightCount, &viewTransform, &shadowLightSpaceMatrix, &shadowLightIndex, shadowLightEntity]
                 (const entt::entity entity,
                  const DirectionalLight& dirLight,
                  const WorldTransform& worldTransform,
                  const ViewTransform& lightViewTransform,
                  const Projection& projection) {
        if (dirLightCount >= maxDirLights) {
            return;
        }
        const std::string p{"dirLights[" + std::to_string(dirLightCount) + "]."};
        // Multiply the rotation of the directional light to the forward direction to get the world direction.
        const auto worldDirection{worldTransform.Value.Rotation * glm::vec3{0.f, 0.f, -1.f}};
        const auto viewDir{CoordUtils::RotateVectorByQuaternion(viewTransform.Rotation, worldDirection)};
        shader->SetUniformVec3(p + "Direction", viewDir);
        shader->SetUniformVec3(p + "Diffuse", dirLight.Diffuse);
        shader->SetUniformVec3(p + "Ambient", dirLight.Ambient);
        shader->SetUniformVec3(p + "Specular", dirLight.Specular);

        if (entity == shadowLightEntity) {
            shadowLightSpaceMatrix = projection.Matrix * lightViewTransform.Value.ToMatrix();
            shadowLightIndex = dirLightCount;
        }
        ++dirLightCount;
    });
    shader->SetUniformInt("NumDirLights", dirLightCount);

    if (!shadowFramebuffer) {
        shadowLightIndex = -1;
    }

    // The sampler2DShadow must always be bound to a depth texture with comparison enabled, even when unused.
    constexpr int shadowTextureUnit{8};
    glBindTextureUnit(shadowTextureUnit, shadowFramebuffer ? shadowFramebuffer->GetDepthAttachmentID() : noShadowTexture);
    glBindSampler(shadowTextureUnit, shadowMapSampler);
    shader->SetUniformInt("ShadowMap", shadowTextureUnit);
    shader->SetUniformInt("ShadowLightIndex", shadowLightIndex);
    shader->SetUniformMat4("LightSpaceMatrix", shadowLightSpaceMatrix);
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
}

ScenePassSystem::~ScenePassSystem() {
    glDeleteSamplers(1, &_shadowMapSampler);
    glDeleteTextures(1, &_noShadowTexture);
}

void ScenePassSystem::Update(entt::registry& registry, RenderContext& context) const {
    RenderPasses::ForEach(registry, context, RenderLayer::SceneMeshes, [&](const entt::entity entity, const RenderTarget& target, const Transform& viewTransform, const glm::mat4& projectionMatrix) {
        RenderPasses::CullAndBind(registry, context, target);
        const auto* const shader{&context.Shaders.Scene};
        shader->UseProgram();
        shader->SetUniformMat4("Projection", projectionMatrix);
        shader->SetUniformMat4("View", viewTransform.ToMatrix());
        shader->SetUniformInt("TextureDiffuse0", DiffuseTextureUnit);
        shader->SetUniformInt("TextureSpecular0", SpecularTextureUnit);

        if (registry.all_of<LitPassTag>(entity)) {
            SetupLighting(shader, viewTransform, _shadowMapSampler, _noShadowTexture, context, registry);
        }

        for (const auto& batch : context.Scene.GetBatches()) {
            // Not null: GpuScene makes no batch for a material that has been released.
            const auto* const material{context.Assets.Materials.Get(batch.Material)};
            assert(material);
            BindMaterial(shader, *material, context.Assets.Textures);
            GpuScene::DrawCommands(batch.FirstCommand, batch.CommandCount);
        }
        glBindVertexArray(0);
    });
}
