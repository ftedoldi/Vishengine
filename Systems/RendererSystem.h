#pragma once

#include "Components/RenderingComponents.h"
#include "Controllers/FramebuffersController.h"
#include "Controllers/MaterialController.h"
#include "Controllers/MeshController.h"
#include "Controllers/ShadersController.h"
#include "Coordinates/Transform.h"
#include "Platform/GpuTimer.h"
#include "RenderingComponents/GpuScene.h"
#include "RenderingComponents/LineDrawer.h"
#include "RenderingComponents/MeshPicker.h"
#include "Shaders/Shader.h"

#include <entt/entt.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>

// Draws the scene into the framebuffers of the RenderTargets. Its state is all about the GPU.
// reads: RenderTarget, LitPassTag, ViewTransform, Projection, WorldTransform, Mesh, PointLight, DirectionalLight, ViewFrustum, EditorCameraTag,
//        BoundingBox, MeshOwner, PickRequest, PickingRay, ViewportSizes, DebugDrawSettings (resources)
// writes: PickResult
class RendererSystem {
public:
    RendererSystem(entt::registry& registry,
                   MaterialController* materialController,
                   MeshController* meshController,
                   ShadersController* shadersController,
                   FramebuffersController* framebuffersController);

    ~RendererSystem();

    RendererSystem(const RendererSystem&) = delete;
    RendererSystem& operator=(const RendererSystem&) = delete;

    void Update(entt::registry& registry);

    [[nodiscard]] const GpuScene& GetGpuScene() const { return _gpuScene; }

private:
    // Adds a PickResult to the PickRequests.
    void _answerPickRequests(entt::registry& registry);

    void _drawSceneMeshes(const glm::mat4& projectionMatrix,
                          const Transform& viewTransform,
                          entt::entity viewEntity,
                          ShaderID shaderId,
                          entt::registry& registry);

    void _drawShadowMap(const glm::mat4& projectionMatrix,
                        const Transform& viewTransform,
                        entt::entity viewEntity,
                        ShaderID shaderId,
                        entt::registry& registry);

    // Culls the scene, on the GPU, for a pass of a render target, and binds the result for drawing.
    void _cullForDrawing(const RenderTarget& renderTarget, const entt::registry& registry);

    // The bounding boxes of the scene, colored by whether they are in the frustum of the editor camera.
    void _drawDebugFrustumIntersections(const glm::mat4& projectionMatrix, const Transform& viewTransform, entt::registry& registry) const;

    void _drawDebugPickingRay(const glm::mat4& projectionMatrix, const Transform& viewTransform, entt::registry& registry) const;

    void _bindMaterial(const Shader* shader, const MaterialData& material) const;

    void _setupLighting(const Shader* shader,
                        const Transform& cameraViewTransform,
                        entt::registry& registry);

    // The framebuffers follow the size of the viewports that display them. Before anything is drawn: resizing a framebuffer clears it.
    void _resizeFramebuffers(const entt::registry& registry) const;

    MaterialController* _materialController{};

    MeshController* _meshController{};

    ShadersController* _shadersController{};

    FramebuffersController* _framebuffersController{};

    GpuScene _gpuScene;

    MeshPicker _meshPicker{};

    LineDrawer _lineDrawer{};

    // Number of cullings done so far in this frame.
    std::size_t _cullingCount{0};

    uint32_t _shadowMapSampler{};

    GpuTimer _gpuTimer{};
};