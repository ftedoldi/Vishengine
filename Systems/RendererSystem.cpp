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
#include "RenderingComponents/LineDrawer.h"
#include "ScopedTimer.h"
#include "Shaders/Shader.h"

#include <glad/gl.h>
#include <algorithm>
#include <span>
#include <vector>

RendererSystem::RendererSystem(entt::dispatcher& windowDispatcher,
                               MaterialController* const materialController,
                               MeshController* const meshController,
                               ShadersController* const shadersController,
                               FramebuffersController* const framebuffersController)
    : _materialController{materialController},
      _meshController{meshController},
      _shadersController{shadersController},
      _framebuffersController{framebuffersController} {
    windowDispatcher.sink<WindowsEvents::FrameBufferSizeChangedEvent>().connect<&RendererSystem::_onFramebufferSizeChanged>(this);

    glCreateBuffers(1, &_globalInstanceSsbo);
    // Optionally pre-size it to avoid early reallocations:
    constexpr GLsizeiptr initialCapacity{4096 * sizeof(InstanceData)};
    glNamedBufferData(_globalInstanceSsbo, initialCapacity, nullptr, GL_DYNAMIC_DRAW);
    _ssboCapacityBytes = initialCapacity;
}

void RendererSystem::Update(entt::registry& registry) {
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
        const auto* const framebuffer{_framebuffersController->GetFramebuffer(renderTarget.FramebufferHandle)};
        assert(framebuffer);
        framebuffer->Bind();

        const auto renderTargetViewpoint{renderTarget.Viewpoint};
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
                _drawDebugFrustumIntersections(viewEntity, pass.ShaderHandle, registry);
            }
        }
    }};

    for (const auto viewEntity : shadowTargets) drawTarget(viewEntity);
    for (const auto viewEntity : otherTargets) drawTarget(viewEntity);
}

void RendererSystem::_drawSceneMeshes(const glm::mat4& projectionMatrix,
                                      const Transform& viewTransform,
                                      const entt::entity viewEntity,
                                      const ShaderID shaderId,
                                      entt::registry& registry) {
    const auto* const shader{_shadersController->GetShader(shaderId)};
    assert(shader);
    shader->UseProgram();
    shader->SetUniformMat4("Projection", projectionMatrix);
    shader->SetUniformMat4("View", viewTransform.ToMatrix());

    // Prendo tutte le directional light in scena e prendo la loro ViewMatrix. Quella corrisponde alla Light matrix che sara' usata
    // per il calcolo delle ombre

    if (registry.all_of<LitPassTag>(viewEntity)) {
        _setupLighting(shader, viewTransform, registry);
    }

    const auto meshGroup = registry.group<Mesh, WorldTransform, RenderableTag>();

    ankerl::unordered_dense::map<uint32_t, std::vector<InstanceData>> perMeshData{};

    perMeshData.reserve(meshGroup.size());

    {
        const auto makeInstanceData{[](const auto &vt) {
            return InstanceData{
                    glm::vec4{vt.Position, vt.Scale},
                    glm::vec4{vt.Rotation.x, vt.Rotation.y, vt.Rotation.z, vt.Rotation.w}};
        }};
        PROFILE_SCOPE("BuildInstances");
        meshGroup.each([&perMeshData, makeInstanceData](const Mesh& mesh, const WorldTransform& meshWorldTransform) {
            auto& vec{perMeshData[mesh.MeshID]};
            vec.push_back(makeInstanceData(meshWorldTransform.Value));
        });
    }

    // Flatten all instance data into one contiguous vector
    std::vector<InstanceData> allInstances{};
    struct DrawRange {
        GLuint meshID{};
        GLuint baseInstance{};
        GLuint instanceCount{};
    };
    std::vector<DrawRange> drawRanges{};
    drawRanges.reserve(perMeshData.size());

    for (const auto& [meshID, viewTransforms] : perMeshData) {
        drawRanges.push_back({
            meshID,
            static_cast<GLuint>(allInstances.size()),
            static_cast<GLuint>(viewTransforms.size())
        });
        allInstances.insert(allInstances.end(), viewTransforms.begin(), viewTransforms.end());
    }

    const auto neededBytes{allInstances.size() * sizeof(InstanceData)};

    if (neededBytes > _ssboCapacityBytes) {
        // Grow with some headroom so we don't reallocate every frame
        _ssboCapacityBytes = neededBytes * 2;
        glNamedBufferData(_globalInstanceSsbo, _ssboCapacityBytes, nullptr, GL_DYNAMIC_DRAW);
    }

    glNamedBufferSubData(_globalInstanceSsbo, 0, neededBytes, allInstances.data());
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, _globalInstanceSsbo);

    {
        PROFILE_SCOPE("DrawLoop");
        using clock = std::chrono::steady_clock;
        clock::duration uniformsTotal{}, uploadTotal{}, drawTotal{};
        size_t totalInstances{0};
        for (const auto& [meshID, baseInstance, instanceCount] : drawRanges) {
            const auto& materialData = _materialController->GetMaterialData(meshID);

            const auto t0 = clock::now();
            shader->SetUniformVec4("DiffuseColor", materialData.ColorDiffuse);
            shader->SetUniformVec3("SpecularColor", materialData.ColorSpecular);
            _bindTextures(shader, materialData.TexturesDiffuse, materialData.TexturesSpecular);

            const auto t1 = clock::now();
            const auto& gpuData{_meshController->GetMeshGpuData(meshID)};

            const auto t2 = clock::now();
            glBindVertexArray(gpuData.Vao);
            glDrawElementsInstancedBaseInstance(
                GL_TRIANGLES,
                static_cast<GLsizei>(gpuData.IndexCount),
                GL_UNSIGNED_INT,
                nullptr,
                instanceCount,
                baseInstance);
            const auto t3 = clock::now();

            uniformsTotal += t1 - t0;
            uploadTotal   += t2 - t1;
            drawTotal     += t3 - t2;
            totalInstances += instanceCount;
        }
        const auto us = [](auto d) {
            return std::chrono::duration_cast<std::chrono::microseconds>(d).count();
        };
        std::cout << "  uniqueMeshes=" << perMeshData.size()
                  << " totalInstances=" << totalInstances
                  << " | Uniforms+Tex=" << us(uniformsTotal) << "us"
                  << " Upload=" << us(uploadTotal) << "us"
                  << " Draw=" << us(drawTotal) << "us\n";
    }
    glBindVertexArray(0);
}

void RendererSystem::_drawShadowMap(const glm::mat4& projectionMatrix,
                                    const Transform& viewTransform,
                                    const entt::entity viewEntity,
                                    const ShaderID shaderId,
                                    entt::registry& registry) {
    const auto* const shader{_shadersController->GetShader(shaderId)};
    assert(shader);
    shader->UseProgram();
    shader->SetUniformMat4("Projection", projectionMatrix);
    shader->SetUniformMat4("View", viewTransform.ToMatrix());

    const auto meshGroup = registry.view<Mesh, WorldTransform>();

    ankerl::unordered_dense::map<uint32_t, std::vector<InstanceData>> perMeshData{};

    perMeshData.reserve(meshGroup.size_hint());

    {
        const auto makeInstanceData{[](const auto &vt) {
            return InstanceData{
                    glm::vec4{vt.Position, vt.Scale},
                    glm::vec4{vt.Rotation.x, vt.Rotation.y, vt.Rotation.z, vt.Rotation.w}};
        }};
        PROFILE_SCOPE("BuildInstances");
        meshGroup.each([&perMeshData, makeInstanceData](const Mesh& mesh, const WorldTransform& meshWorldTransform) {
            auto& vec{perMeshData[mesh.MeshID]};
            vec.push_back(makeInstanceData(meshWorldTransform.Value));
        });
    }

    // Flatten all instance data into one contiguous vector
    std::vector<InstanceData> allInstances{};
    struct DrawRange {
        GLuint meshID{};
        GLuint baseInstance{};
        GLuint instanceCount{};
    };
    std::vector<DrawRange> drawRanges{};
    drawRanges.reserve(perMeshData.size());

    for (const auto& [meshID, viewTransforms] : perMeshData) {
        drawRanges.push_back({
            meshID,
            static_cast<GLuint>(allInstances.size()),
            static_cast<GLuint>(viewTransforms.size())
        });
        allInstances.insert(allInstances.end(), viewTransforms.begin(), viewTransforms.end());
    }

    const auto neededBytes{allInstances.size() * sizeof(InstanceData)};
    if (neededBytes == 0) {
        return;
    }
    if (neededBytes > _ssboCapacityBytes) {
        _ssboCapacityBytes = neededBytes * 2;
        glNamedBufferData(_globalInstanceSsbo, _ssboCapacityBytes, nullptr, GL_DYNAMIC_DRAW);
    }

    glNamedBufferSubData(_globalInstanceSsbo, 0, neededBytes, allInstances.data());
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, _globalInstanceSsbo);

    {
        PROFILE_SCOPE("DrawLoop");
        for (const auto& [meshID, baseInstance, instanceCount] : drawRanges) {
            const auto& gpuData{_meshController->GetMeshGpuData(meshID)};

            glBindVertexArray(gpuData.Vao);
            glDrawElementsInstancedBaseInstance(
                GL_TRIANGLES,
                static_cast<GLsizei>(gpuData.IndexCount),
                GL_UNSIGNED_INT,
                nullptr,
                instanceCount,
                baseInstance);
        }
    }
    glBindVertexArray(0);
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

    constexpr int maxDirLights{4};
    int dirLightCount{0};
    glm::mat4 primaryLightSpaceMatrix{1.f};
    bool hasPrimaryShadowLight{false};
    const auto dirView{registry.view<DirectionalLight, WorldTransform, ViewTransform, Projection>()};
    dirView.each([shader, &dirLightCount, &cameraViewTransform, &primaryLightSpaceMatrix, &hasPrimaryShadowLight]
                 (const DirectionalLight& dirLight,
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

        // The primary directional light (index 0) drives the shadow map.
        if (dirLightCount == 0) {
            primaryLightSpaceMatrix = projection.Matrix * viewTransform.Value.ToMatrix();
            hasPrimaryShadowLight = true;
        }
        ++dirLightCount;
    });
    shader->SetUniformInt("NumDirLights", dirLightCount);

    shader->SetUniformMat4("LightSpaceMatrix", primaryLightSpaceMatrix);

    const auto* const shadowFramebuffer{_framebuffersController->GetFramebuffer(FramebufferID::Shadow)};
    if (hasPrimaryShadowLight && shadowFramebuffer != nullptr) {
        constexpr int shadowTextureUnit{8};
        glBindTextureUnit(shadowTextureUnit, shadowFramebuffer->GetDepthAttachmentID());
        shader->SetUniformInt("ShadowMap", shadowTextureUnit);
        shader->SetBool("HasShadowMap", true);
    } else {
        shader->SetBool("HasShadowMap", false);
    }
}

void RendererSystem::_onFramebufferSizeChanged(const WindowsEvents::FrameBufferSizeChangedEvent frameBufferSizeChangedEvent) const {
    _framebuffersController->ResizeAll(static_cast<int32_t>(frameBufferSizeChangedEvent.Width),
                                       static_cast<int32_t>(frameBufferSizeChangedEvent.Height));
}