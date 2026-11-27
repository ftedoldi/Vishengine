#pragma once

#include "Components/RenderingComponents.h"
#include "Controllers/FramebuffersController.h"
#include "Controllers/MaterialController.h"
#include "Controllers/MeshController.h"
#include "Controllers/ShadersController.h"
#include "Coordinates/Transform.h"
#include "Events/WindowEvents.h"
#include "Platform/GpuTimer.h"
#include "Shaders/Shader.h"

#include <entt/entt.hpp>

#include <memory>
#include <span>

class RendererSystem {
public:
    RendererSystem(entt::dispatcher& windowDispatcher,
                   MaterialController* materialController,
                   MeshController* meshController,
                   ShadersController* shadersController,
                   FramebuffersController* framebuffersController);

    ~RendererSystem();

    RendererSystem(const RendererSystem&) = delete;
    RendererSystem& operator=(const RendererSystem&) = delete;

    void Update(entt::registry& registry);

private:
    void _drawSceneMeshes(const glm::mat4& projectionMatrix,
                          const Transform& viewTransform,
                          entt::entity viewEntity,
                          ShaderID shaderId,
                          entt::registry& registry);

    void _drawShadowMap(const glm::mat4& projectionMatrix,
                        const Transform& viewTransform,
                        ShaderID shaderId,
                        entt::registry& registry);

    // Draws every (Mesh, WorldTransform) of meshView with one instanced draw call per mesh.
    template<typename MeshView>
    void _drawMeshInstances(const MeshView& meshView, const Shader* shader, bool bindMaterials);

    // Writes instances to the next free region of the instance buffer and binds that region to SSBO binding 0.
    void _uploadInstances(std::span<const InstanceData> instances);

    void _drawDebugFrustumIntersections(entt::entity viewEntity, ShaderID shaderId, entt::registry& registry);

    void _bindTextures(const Shader* shader,
                       std::span<const std::shared_ptr<Texture>> diffuseTextures,
                       std::span<const std::shared_ptr<Texture>> specularTextures);

    void _setupLighting(const Shader* shader,
                        const Transform& cameraViewTransform,
                        entt::registry& registry);

    void _onFramebufferSizeChanged(WindowsEvents::FrameBufferSizeChangedEvent frameBufferSizeChangedEvent) const;

    MaterialController* _materialController{};

    MeshController* _meshController{};

    ShadersController* _shadersController{};

    FramebuffersController* _framebuffersController{};

    uint32_t _globalInstanceSsbo{};

    size_t _ssboCapacityBytes{};

    // Where the next pass of the current frame writes its instances.
    size_t _ssboWriteOffsetBytes{};

    size_t _ssboOffsetAlignment{1};

    uint32_t _shadowMapSampler{};

    GpuTimer _gpuTimer{};
};