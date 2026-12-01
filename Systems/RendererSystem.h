#pragma once

#include "Components/RenderingComponents.h"
#include "Controllers/FramebuffersController.h"
#include "Controllers/MaterialController.h"
#include "Controllers/MeshController.h"
#include "Controllers/ShadersController.h"
#include "Coordinates/Transform.h"
#include "Events/EditorEvents.h"
#include "Platform/GpuTimer.h"
#include "RenderingComponents/GpuScene.h"
#include "RenderingComponents/MeshPicker.h"
#include "Shaders/Shader.h"

#include <entt/entt.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>

class RendererSystem {
public:
    RendererSystem(entt::registry& registry,
                   entt::dispatcher& dispatcher,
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

    void _drawDebugFrustumIntersections(entt::entity viewEntity, ShaderID shaderId, entt::registry& registry);

    void _bindMaterial(const Shader* shader, const MaterialData& material) const;

    void _setupLighting(const Shader* shader,
                        const Transform& cameraViewTransform,
                        entt::registry& registry);

    void _onViewportResized(EditorEvents::ViewportResizedEvent viewportResizedEvent);

    // Applies the viewport sizes requested since the last frame, before anything is drawn into those framebuffers.
    void _applyPendingResizes();

    MaterialController* _materialController{};

    MeshController* _meshController{};

    ShadersController* _shadersController{};

    FramebuffersController* _framebuffersController{};

    GpuScene _gpuScene;

    MeshPicker _meshPicker{};

    // Number of cullings done so far in this frame.
    std::size_t _cullingCount{0};

    uint32_t _shadowMapSampler{};

    GpuTimer _gpuTimer{};

    ankerl::unordered_dense::map<FramebufferID, glm::ivec2> _pendingResizes{};
};