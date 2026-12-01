#include "RendererSystem.h"

#include "Components/BoundingBox.h"
#include "Components/Camera/EditorCameraTag.h"
#include "Components/Camera/ViewFrustum.h"
#include "Components/Lights/DirectionalLight.h"
#include "Components/Lights/PointLight.h"
#include "Components/Mesh.h"
#include "Components/MeshNode.h"
#include "Components/PickingComponents.h"
#include "Components/Projections.h"
#include "Components/RenderingComponents.h"
#include "Components/Transforms/ViewTransform.h"
#include "Components/Transforms/WorldTransform.h"
#include "Coordinates/CoordinateUtils.h"
#include "Platform/Framebuffer.h"
#include "Platform/Profiler.h"
#include "Resources/DebugDrawSettings.h"
#include "Resources/ViewportSizes.h"
#include "ScopedTimer.h"
#include "Shaders/Shader.h"

#include <glad/gl.h>
#include <algorithm>
#include <vector>

namespace {

constexpr int DiffuseTextureUnit{0};
constexpr int SpecularTextureUnit{1};

}

RendererSystem::RendererSystem(entt::registry& registry,
                               MaterialController* const materialController,
                               MeshController* const meshController,
                               ShadersController* const shadersController,
                               FramebuffersController* const framebuffersController)
    : _materialController{materialController},
      _meshController{meshController},
      _shadersController{shadersController},
      _framebuffersController{framebuffersController},
      _gpuScene{registry, *meshController, *materialController} {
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
    constexpr float borderDepth[]{1.f, 1.f, 1.f, 1.f};
    glSamplerParameterfv(_shadowMapSampler, GL_TEXTURE_BORDER_COLOR, borderDepth);
}

RendererSystem::~RendererSystem() {
    glDeleteSamplers(1, &_shadowMapSampler);
}

void RendererSystem::Update(entt::registry& registry) {
    _resizeFramebuffers(registry);

    const auto viewEntities{registry.view<const RenderTarget>()};

    // Partition into shadow-producing targets and the rest so shadow maps are
    // populated before any pass that samples them.
    std::vector<entt::entity> shadowTargets;
    std::vector<entt::entity> otherTargets;
    shadowTargets.reserve(viewEntities.size());
    otherTargets.reserve(viewEntities.size());
    for (const auto [viewEntity, renderTarget] : viewEntities.each()) {
        const bool hasShadowPass{std::any_of(renderTarget.Passes.begin(), renderTarget.Passes.end(), [](const RenderPass& p) {
            return p.LayersMask.Layers.test(static_cast<size_t>(RenderLayer::ShadowCasters));
        })};
        (hasShadowPass ? shadowTargets : otherTargets).push_back(viewEntity);
    }

    const auto drawTarget{[this, &registry](const entt::entity viewEntity) {
        const auto& renderTarget{registry.get<RenderTarget>(viewEntity)};
        const auto renderTargetViewpoint{renderTarget.Viewpoint};
        // The viewpoint (e.g. a light) may have been deleted from the editor.
        if (!registry.valid(renderTargetViewpoint) || !registry.all_of<ViewTransform, Projection>(renderTargetViewpoint)) {
            return;
        }

        const auto* const framebuffer{_framebuffersController->GetFramebuffer(renderTarget.FramebufferHandle)};
        assert(framebuffer);
        framebuffer->Bind();

        const auto& viewPointViewTransform{registry.get<ViewTransform>(renderTargetViewpoint).Value};
        const auto& viewPointProjectionMatrix{registry.get<Projection>(renderTargetViewpoint).Matrix};

        for (const auto& pass : renderTarget.Passes) {
            // Draw on the shadow map.
            if (pass.LayersMask.Layers.test(static_cast<size_t>(RenderLayer::ShadowCasters))) {
                _drawShadowMap(viewPointProjectionMatrix, viewPointViewTransform, viewEntity, pass.ShaderHandle, registry);
            }

            // Draw actual scene.
            if (pass.LayersMask.Layers.test(static_cast<size_t>(RenderLayer::SceneMeshes))) {
                _drawSceneMeshes(viewPointProjectionMatrix, viewPointViewTransform, viewEntity, pass.ShaderHandle, registry);
            }

            // Draw debug.
            if (pass.LayersMask.Layers.test(static_cast<size_t>(RenderLayer::DebugFrustumIntersections))) {
                _drawDebugFrustumIntersections(viewPointProjectionMatrix, viewPointViewTransform, registry);
            }
            if (pass.LayersMask.Layers.test(static_cast<size_t>(RenderLayer::DebugPickingRay))) {
                _drawDebugPickingRay(viewPointProjectionMatrix, viewPointViewTransform, registry);
            }
        }
    }};

    _gpuTimer.Begin();
    {
        PROFILE_SCOPE("GPU scene update");
        _gpuScene.Update();
    }
    _cullingCount = 0;
    for (const auto viewEntity : shadowTargets) drawTarget(viewEntity);
    for (const auto viewEntity : otherTargets) drawTarget(viewEntity);
    _answerPickRequests(registry);
    _gpuTimer.End();

    if (const auto gpuMilliseconds{_gpuTimer.GetLatestMilliseconds()}) {
        Profiler::Record("Renderer (GPU)", *gpuMilliseconds);
    }
}

void RendererSystem::_answerPickRequests(entt::registry& registry) {
    for (const auto [requestEntity, request] : registry.view<const PickRequest>(entt::exclude<PickResult>).each()) {
        PROFILE_SCOPE("Pick request");
        auto hit{_meshPicker.Pick(_gpuScene, _cullingCount++, *_materialController, *_shadersController->GetShader(ShaderID::InstanceCulling),
                                  *_shadersController->GetShader(ShaderID::Picking), request)};
        if (hit) {
            if (const auto* const owner{registry.try_get<MeshOwner>(hit->Entity)}; owner && registry.valid(owner->Node)) {
                hit->Entity = owner->Node;
            }
        }
        registry.emplace<PickResult>(requestEntity, hit);
    }
}

void RendererSystem::_cullForDrawing(const RenderTarget& renderTarget, const entt::registry& registry) {
    auto cullingViewpoint{renderTarget.CullingViewpoint};
    if (!registry.valid(cullingViewpoint) || !registry.all_of<ViewTransform, Projection>(cullingViewpoint)) {
        cullingViewpoint = renderTarget.Viewpoint;
    }
    const auto& viewTransform{registry.get<ViewTransform>(cullingViewpoint).Value};
    const auto& projectionMatrix{registry.get<Projection>(cullingViewpoint).Matrix};

    const auto view{_cullingCount++};
    _gpuScene.Cull(view, FrustumUtils::FromMatrix(projectionMatrix * viewTransform.ToMatrix()), *_shadersController->GetShader(ShaderID::InstanceCulling));
    _gpuScene.BindForDrawing(view);
}

void RendererSystem::_drawSceneMeshes(const glm::mat4& projectionMatrix,
                                      const Transform& viewTransform,
                                      const entt::entity viewEntity,
                                      const ShaderID shaderId,
                                      entt::registry& registry) {
    PROFILE_SCOPE("Scene pass (CPU)");
    _cullForDrawing(registry.get<RenderTarget>(viewEntity), registry);
    const auto* const shader{_shadersController->GetShader(shaderId)};
    assert(shader);
    shader->UseProgram();
    shader->SetUniformMat4("Projection", projectionMatrix);
    shader->SetUniformMat4("View", viewTransform.ToMatrix());
    shader->SetUniformInt("TextureDiffuse0", DiffuseTextureUnit);
    shader->SetUniformInt("TextureSpecular0", SpecularTextureUnit);

    if (registry.all_of<LitPassTag>(viewEntity)) {
        _setupLighting(shader, viewTransform, registry);
    }

    for (const auto& batch : _gpuScene.GetBatches()) {
        _bindMaterial(shader, _materialController->GetMaterialData(batch.MeshID));
        GpuScene::DrawCommands(batch.FirstCommand, batch.CommandCount);
    }
    glBindVertexArray(0);
}

void RendererSystem::_drawShadowMap(const glm::mat4& projectionMatrix,
                                    const Transform& viewTransform,
                                    const entt::entity viewEntity,
                                    const ShaderID shaderId,
                                    entt::registry& registry) {
    PROFILE_SCOPE("Shadow pass (CPU)");
    _cullForDrawing(registry.get<RenderTarget>(viewEntity), registry);
    const auto* const shader{_shadersController->GetShader(shaderId)};
    assert(shader);
    shader->UseProgram();
    shader->SetUniformMat4("Projection", projectionMatrix);
    shader->SetUniformMat4("View", viewTransform.ToMatrix());

    // No material is needed: everything is drawn at once.
    GpuScene::DrawCommands(0, _gpuScene.GetCommandCount());
    glBindVertexArray(0);
}

void RendererSystem::_drawDebugFrustumIntersections(const glm::mat4& projectionMatrix, const Transform& viewTransform, entt::registry& registry) const {
    registry.view<const ViewFrustum, const EditorCameraTag>().each([&](const ViewFrustum& editorCameraFrustum) {
        auto insideBatch{_lineDrawer.BeginBatch(viewTransform, projectionMatrix, {1.f, 0.f, 0.f})};
        auto outsideBatch{_lineDrawer.BeginBatch(viewTransform, projectionMatrix, {0.f, 1.f, 0.f})};

        registry.view<const BoundingBox, const WorldTransform>().each([&](const BoundingBox& boundingBox, const WorldTransform& worldTransform) {
            const auto worldBox{CoordUtils::TransformBox(boundingBox.Box, worldTransform.Value)};
            auto& target{FrustumUtils::IntersectsFrustum(worldBox, editorCameraFrustum.Value) ? insideBatch : outsideBatch};
            target.AddBox(worldBox.Min, worldBox.Max);
        });
    });
}

void RendererSystem::_drawDebugPickingRay(const glm::mat4& projectionMatrix, const Transform& viewTransform, entt::registry& registry) const {
    const auto* const settings{registry.ctx().find<const DebugDrawSettings>()};
    if (!settings || !settings->ShowPickingRay) {
        return;
    }
    auto batch{_lineDrawer.BeginBatch(viewTransform, projectionMatrix)};
    registry.view<const PickingRay>().each([&batch](const PickingRay& ray) { batch.AddLine(ray.Start, ray.End); });
}

void RendererSystem::_bindMaterial(const Shader* const shader, const MaterialData& material) const {
    shader->SetUniformVec4("DiffuseColor", material.ColorDiffuse);
    shader->SetUniformVec3("SpecularColor", material.ColorSpecular);
    shader->SetBool("HasTextureDiffuse", !material.TexturesDiffuse.empty());
    shader->SetBool("HasTextureSpecular", !material.TexturesSpecular.empty());
    if (!material.TexturesDiffuse.empty()) {
        material.TexturesDiffuse.front()->BindTexture(DiffuseTextureUnit);
    }
    if (!material.TexturesSpecular.empty()) {
        material.TexturesSpecular.front()->BindTexture(SpecularTextureUnit);
    }
}

void RendererSystem::_setupLighting(const Shader* const shader,
                                    const Transform& cameraViewTransform,
                                    entt::registry& registry) {
    constexpr int maxPointLights{16};
    int pointLightCount{0};
    const auto pointView{registry.view<const PointLight, const WorldTransform>()};
    pointView.each([shader, &pointLightCount, &cameraViewTransform](const PointLight& pointLight, const WorldTransform& lightWorldTransform) {
        if (pointLightCount >= maxPointLights) {
            return;
        }
        const std::string p{"pointLights[" + std::to_string(pointLightCount) + "]."};
        shader->SetUniformVec3(p + "Position", cameraViewTransform.Cumulate(lightWorldTransform.Value).Position);
        shader->SetUniformVec3(p + "Diffuse", pointLight.Diffuse);
        shader->SetUniformVec3(p + "Ambient", pointLight.Ambient);
        shader->SetUniformVec3(p + "Specular", pointLight.Specular);
        shader->SetUniformFloat(p + "Constant", pointLight.Constant);
        shader->SetUniformFloat(p + "Linear", pointLight.Linear);
        shader->SetUniformFloat(p + "Quadratic", pointLight.Quadratic);
        ++pointLightCount;
    });
    shader->SetUniformInt("NumPointLights", pointLightCount);

    // The shadow-casting light is the viewpoint of the render target that fills the shadow map.
    entt::entity shadowLightEntity{entt::null};
    for (const auto [entity, renderTarget] : registry.view<const RenderTarget>().each()) {
        if (renderTarget.FramebufferHandle == FramebufferID::Shadow) {
            shadowLightEntity = renderTarget.Viewpoint;
            break;
        }
    }

    constexpr int maxDirLights{4};
    int dirLightCount{0};
    glm::mat4 shadowLightSpaceMatrix{1.f};
    int shadowLightIndex{-1};
    const auto dirView{registry.view<const DirectionalLight, const WorldTransform, const ViewTransform, const Projection>()};
    dirView.each([shader, &dirLightCount, &cameraViewTransform, &shadowLightSpaceMatrix, &shadowLightIndex, shadowLightEntity]
                 (const entt::entity entity,
                  const DirectionalLight& dirLight,
                  const WorldTransform& worldTransform,
                  const ViewTransform& viewTransform,
                  const Projection& projection) {
        if (dirLightCount >= maxDirLights) {
            return;
        }
        const std::string p{"dirLights[" + std::to_string(dirLightCount) + "]."};
        // Multiply the rotation of the directional light to the forward direction to get the world direction.
        const auto worldDirection{worldTransform.Value.Rotation * glm::vec3{0.f, 0.f, -1.f}};
        const auto viewDir{CoordUtils::RotateVectorByQuaternion(cameraViewTransform.Rotation, worldDirection)};
        shader->SetUniformVec3(p + "Direction", viewDir);
        shader->SetUniformVec3(p + "Diffuse", dirLight.Diffuse);
        shader->SetUniformVec3(p + "Ambient", dirLight.Ambient);
        shader->SetUniformVec3(p + "Specular", dirLight.Specular);

        if (entity == shadowLightEntity) {
            shadowLightSpaceMatrix = projection.Matrix * viewTransform.Value.ToMatrix();
            shadowLightIndex = dirLightCount;
        }
        ++dirLightCount;
    });
    shader->SetUniformInt("NumDirLights", dirLightCount);

    const auto* const shadowFramebuffer{_framebuffersController->GetFramebuffer(FramebufferID::Shadow)};
    if (shadowFramebuffer == nullptr) {
        shadowLightIndex = -1;
    }

    // The sampler2DShadow must always be bound to a depth texture with comparison enabled, even when unused.
    constexpr int shadowTextureUnit{8};
    if (shadowFramebuffer != nullptr) {
        glBindTextureUnit(shadowTextureUnit, shadowFramebuffer->GetDepthAttachmentID());
        glBindSampler(shadowTextureUnit, _shadowMapSampler);
    }
    shader->SetUniformInt("ShadowMap", shadowTextureUnit);
    shader->SetUniformInt("ShadowLightIndex", shadowLightIndex);
    shader->SetUniformMat4("LightSpaceMatrix", shadowLightSpaceMatrix);
}

void RendererSystem::_resizeFramebuffers(const entt::registry& registry) const {
    if (const auto* const viewportSizes{registry.ctx().find<ViewportSizes>()}) {
        for (const auto& [framebufferID, size] : viewportSizes->Sizes) {
            // It does nothing when the size has not changed.
            _framebuffersController->Resize(framebufferID, size.x, size.y);
        }
    }
}
