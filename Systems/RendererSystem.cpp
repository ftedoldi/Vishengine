#include "RendererSystem.h"

#include "Components/BoundingBox.h"
#include "Components/Camera/Camera.h"
#include "Components/Camera/EditorCameraTag.h"
#include "Components/Lights/DirectionalLight.h"
#include "Components/Lights/PointLight.h"
#include "Components/Mesh.h"
#include "Components/Projections.h"
#include "Components/RenderingComponents.h"
#include "Components/Transforms/ViewTransform.h"
#include "Components/Transforms/WorldTransform.h"
#include "Coordinates/CoordinateUtils.h"
#include "Platform/Framebuffer.h"
#include "Platform/Profiler.h"
#include "RenderingComponents/LineDrawer.h"
#include "ScopedTimer.h"
#include "Shaders/Shader.h"

#include <glad/gl.h>
#include <algorithm>
#include <span>
#include <vector>

RendererSystem::RendererSystem(entt::dispatcher& dispatcher,
                               MaterialController* const materialController,
                               MeshController* const meshController,
                               ShadersController* const shadersController,
                               FramebuffersController* const framebuffersController)
    : _materialController{materialController},
      _meshController{meshController},
      _shadersController{shadersController},
      _framebuffersController{framebuffersController} {
    dispatcher.sink<EditorEvents::ViewportResizedEvent>().connect<&RendererSystem::_onViewportResized>(this);

    glCreateBuffers(1, &_globalInstanceSsbo);
    // Pre-size it to avoid early reallocations.
    constexpr GLsizeiptr initialCapacity{4096 * sizeof(InstanceData)};
    glNamedBufferData(_globalInstanceSsbo, initialCapacity, nullptr, GL_DYNAMIC_DRAW);
    _ssboCapacityBytes = initialCapacity;

    GLint ssboOffsetAlignment{};
    glGetIntegerv(GL_SHADER_STORAGE_BUFFER_OFFSET_ALIGNMENT, &ssboOffsetAlignment);
    _ssboOffsetAlignment = static_cast<size_t>(std::max(ssboOffsetAlignment, 1));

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
    glDeleteBuffers(1, &_globalInstanceSsbo);
}

void RendererSystem::Update(entt::registry& registry) {
    _applyPendingResizes();

    const auto viewEntities{registry.view<RenderTarget>()};

    // Partition into shadow-producing targets and the rest so shadow maps are
    // populated before any pass that samples them.
    std::vector<entt::entity> shadowTargets;
    std::vector<entt::entity> otherTargets;
    shadowTargets.reserve(viewEntities.size());
    otherTargets.reserve(viewEntities.size());
    for (const auto viewEntity : viewEntities) {
        const auto& renderTarget{registry.get<RenderTarget>(viewEntity)};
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
                _drawShadowMap(viewPointProjectionMatrix, viewPointViewTransform, pass.ShaderHandle, registry);
            }

            // Draw actual scene.
            if (pass.LayersMask.Layers.test(static_cast<size_t>(RenderLayer::SceneMeshes))) {
                _drawSceneMeshes(viewPointProjectionMatrix, viewPointViewTransform, viewEntity, pass.ShaderHandle, registry);
            }

            // Draw debug.
            if (pass.LayersMask.Layers.test(static_cast<size_t>(RenderLayer::DebugFrustumIntersections))) {
                _drawDebugFrustumIntersections(viewEntity, pass.ShaderHandle, registry);
            }
        }
    }};

    // Orphan last frame's instance data: the driver hands out fresh storage instead of waiting for the GPU to finish
    // reading it, and the passes of this frame fill the buffer from the start again.
    glNamedBufferData(_globalInstanceSsbo, static_cast<GLsizeiptr>(_ssboCapacityBytes), nullptr, GL_DYNAMIC_DRAW);
    _ssboWriteOffsetBytes = 0;

    _gpuTimer.Begin();
    for (const auto viewEntity : shadowTargets) drawTarget(viewEntity);
    for (const auto viewEntity : otherTargets) drawTarget(viewEntity);
    _gpuTimer.End();

    if (const auto gpuMilliseconds{_gpuTimer.GetLatestMilliseconds()}) {
        Profiler::Record("Renderer (GPU)", *gpuMilliseconds);
    }
}

template<typename MeshView>
void RendererSystem::_drawMeshInstances(const MeshView& meshView, const Shader* const shader, const bool bindMaterials) {
    // Group the instances by mesh so that every mesh is drawn with a single instanced draw call.
    ankerl::unordered_dense::map<uint32_t, std::vector<InstanceData>> instancesPerMesh{};
    meshView.each([&instancesPerMesh](const Mesh& mesh, const WorldTransform& meshWorldTransform) {
        const auto& transform{meshWorldTransform.Value};
        instancesPerMesh[mesh.MeshID].push_back(InstanceData{
            glm::vec4{transform.Position, transform.Scale},
            glm::vec4{transform.Rotation.x, transform.Rotation.y, transform.Rotation.z, transform.Rotation.w}});
    });

    // Flatten the instances into one contiguous array; each mesh draws its own range of it.
    struct DrawRange {
        uint32_t MeshID{};
        GLuint BaseInstance{};
        GLuint InstanceCount{};
    };
    std::vector<InstanceData> allInstances{};
    std::vector<DrawRange> drawRanges{};
    drawRanges.reserve(instancesPerMesh.size());
    for (const auto& [meshID, instances] : instancesPerMesh) {
        drawRanges.push_back({meshID, static_cast<GLuint>(allInstances.size()), static_cast<GLuint>(instances.size())});
        allInstances.insert(allInstances.end(), instances.begin(), instances.end());
    }

    if (allInstances.empty()) {
        return;
    }
    _uploadInstances(allInstances);

    for (const auto& [meshID, baseInstance, instanceCount] : drawRanges) {
        if (bindMaterials) {
            const auto& materialData{_materialController->GetMaterialData(meshID)};
            shader->SetUniformVec4("DiffuseColor", materialData.ColorDiffuse);
            shader->SetUniformVec3("SpecularColor", materialData.ColorSpecular);
            _bindTextures(shader, materialData.TexturesDiffuse, materialData.TexturesSpecular);
        }

        const auto& gpuData{_meshController->GetMeshGpuData(meshID)};
        glBindVertexArray(gpuData.Vao);
        glDrawElementsInstancedBaseInstance(
            GL_TRIANGLES,
            static_cast<GLsizei>(gpuData.IndexCount),
            GL_UNSIGNED_INT,
            nullptr,
            static_cast<GLsizei>(instanceCount),
            baseInstance);
    }
    glBindVertexArray(0);
}

void RendererSystem::_uploadInstances(const std::span<const InstanceData> instances) {
    const auto sizeBytes{instances.size_bytes()};

    // Every pass of the frame writes to its own region, so a pass never overwrites instance data that an earlier pass
    // of the same frame may still be reading on the GPU.
    auto offsetBytes{(_ssboWriteOffsetBytes + _ssboOffsetAlignment - 1) / _ssboOffsetAlignment * _ssboOffsetAlignment};
    if (offsetBytes + sizeBytes > _ssboCapacityBytes) {
        // Reallocating gives the buffer new storage; draws already submitted keep reading the old one.
        _ssboCapacityBytes = std::max(_ssboCapacityBytes * 2, sizeBytes * 2);
        glNamedBufferData(_globalInstanceSsbo, static_cast<GLsizeiptr>(_ssboCapacityBytes), nullptr, GL_DYNAMIC_DRAW);
        offsetBytes = 0;
    }

    glNamedBufferSubData(_globalInstanceSsbo, static_cast<GLintptr>(offsetBytes), static_cast<GLsizeiptr>(sizeBytes), instances.data());
    glBindBufferRange(GL_SHADER_STORAGE_BUFFER, 0, _globalInstanceSsbo, static_cast<GLintptr>(offsetBytes), static_cast<GLsizeiptr>(sizeBytes));
    _ssboWriteOffsetBytes = offsetBytes + sizeBytes;
}

void RendererSystem::_drawSceneMeshes(const glm::mat4& projectionMatrix,
                                      const Transform& viewTransform,
                                      const entt::entity viewEntity,
                                      const ShaderID shaderId,
                                      entt::registry& registry) {
    PROFILE_SCOPE("Scene pass (CPU)");
    const auto* const shader{_shadersController->GetShader(shaderId)};
    assert(shader);
    shader->UseProgram();
    shader->SetUniformMat4("Projection", projectionMatrix);
    shader->SetUniformMat4("View", viewTransform.ToMatrix());

    if (registry.all_of<LitPassTag>(viewEntity)) {
        _setupLighting(shader, viewTransform, registry);
    }

    // Only the meshes that survived frustum culling.
    _drawMeshInstances(registry.group<Mesh, WorldTransform, RenderableTag>(), shader, true);
}

void RendererSystem::_drawShadowMap(const glm::mat4& projectionMatrix,
                                    const Transform& viewTransform,
                                    const ShaderID shaderId,
                                    entt::registry& registry) {
    PROFILE_SCOPE("Shadow pass (CPU)");
    const auto* const shader{_shadersController->GetShader(shaderId)};
    assert(shader);
    shader->UseProgram();
    shader->SetUniformMat4("Projection", projectionMatrix);
    shader->SetUniformMat4("View", viewTransform.ToMatrix());

    // Every mesh: objects outside the camera frustum can still cast shadows into it.
    _drawMeshInstances(registry.view<Mesh, WorldTransform>(), shader, false);
}

void RendererSystem::_drawDebugFrustumIntersections(const entt::entity viewEntity, const ShaderID shaderId, entt::registry& registry) {
    const auto& debugFrustumCameraProjectionMatrix{registry.get<Projection>(viewEntity).Matrix};

    const auto* const shader{_shadersController->GetShader(shaderId)};
    shader->UseProgram();
    shader->SetUniformMat4("Projection", debugFrustumCameraProjectionMatrix);

    const auto editorCamView{registry.view<Camera, EditorCameraTag>()};

    editorCamView.each([viewEntity, &registry](entt::entity, const Camera& editorCamera) {
        auto insideBatch{LineDrawer::Get().BeginBatch(viewEntity, {1.f, 0.f, 0.f})};
        auto outsideBatch{LineDrawer::Get().BeginBatch(viewEntity, {0.f, 1.f, 0.f})};

        for (auto entity : registry.view<BoundingBox, WorldTransform>()) {
            const auto worldBox = CoordUtils::ComputeWorldSpaceBox(entity, registry);
            auto& target{FrustumUtils::IntersectsFrustum(worldBox, editorCamera.ViewFrustum)
                           ? insideBatch : outsideBatch};
            target.AddBox(worldBox.Min, worldBox.Max);
        }
    });
}

void RendererSystem::_bindTextures(const Shader* const shader,
                                   const std::span<const std::shared_ptr<Texture>> diffuseTextures,
                                   const std::span<const std::shared_ptr<Texture>> specularTextures) {
    int currentTextureIndex{0};

    shader->SetBool("HasTextureDiffuse", !diffuseTextures.empty());
    shader->SetBool("HasTextureSpecular", !specularTextures.empty());

    for (unsigned i{0}; i < diffuseTextures.size(); ++i) {
        shader->SetUniformInt("TextureDiffuse" + std::to_string(i), currentTextureIndex);
        diffuseTextures[i]->BindTexture(currentTextureIndex++);
    }
    for (unsigned i{0}; i < specularTextures.size(); ++i) {
        shader->SetUniformInt("TextureSpecular" + std::to_string(i), currentTextureIndex);
        specularTextures[i]->BindTexture(currentTextureIndex++);
    }
}

void RendererSystem::_setupLighting(const Shader* const shader,
                                    const Transform& cameraViewTransform,
                                    entt::registry& registry) {
    constexpr int maxPointLights{16};
    int pointLightCount{0};
    const auto pointView{registry.view<PointLight, WorldTransform>()};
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
    for (const auto [entity, renderTarget] : registry.view<RenderTarget>().each()) {
        if (renderTarget.FramebufferHandle == FramebufferID::Shadow) {
            shadowLightEntity = renderTarget.Viewpoint;
            break;
        }
    }

    constexpr int maxDirLights{4};
    int dirLightCount{0};
    glm::mat4 shadowLightSpaceMatrix{1.f};
    int shadowLightIndex{-1};
    const auto dirView{registry.view<DirectionalLight, WorldTransform, ViewTransform, Projection>()};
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

void RendererSystem::_onViewportResized(const EditorEvents::ViewportResizedEvent viewportResizedEvent) {
    // The event is raised while the UI is drawn, i.e. after this frame was rendered: resizing now would display an
    // empty texture for one frame. The resize is applied at the beginning of the next frame instead.
    _pendingResizes[viewportResizedEvent.Framebuffer] = glm::ivec2{viewportResizedEvent.Width, viewportResizedEvent.Height};
}

void RendererSystem::_applyPendingResizes() {
    for (const auto& [framebufferID, size] : _pendingResizes) {
        if (size.x > 0 && size.y > 0) {
            _framebuffersController->Resize(framebufferID, size.x, size.y);
        }
    }
    _pendingResizes.clear();
}