#pragma once

#include "AssetStores/AssetLibrary.h"
#include "Debug/DebugPipeline.h"
#include "Platform/Gpu/GpuDevice.h"
#include "Platform/Gpu/GpuTimer.h"
#include "RenderingComponents/FramebufferStore.h"
#include "RenderingComponents/GpuScene.h"
#include "RenderingComponents/RenderContext.h"
#include "RenderingComponents/RenderShaders.h"
#include "Systems/Rendering/MeshPickSystem.h"
#include "Systems/Rendering/ScenePassSystem.h"
#include "Systems/Rendering/ToneMappingSystem.h"

#include <entt/entt.hpp>

/**
 * \brief Draws the scene: the only one that knows what is drawn in a frame, and in which order. What helps to debug is
 *  drawn after it, by the DebugPipeline.
 */
class RenderPipeline {
public:
    /**
     * \brief Makes the pipeline of a scene.
     * \param registry The registry of the scene. It outlives the pipeline.
     * \param device The GPU device. It outlives the pipeline.
     * \param assets What the scene is drawn with. It outlives the pipeline.
     * \param shaders The shaders of the engine. They outlive the pipeline.
     * \param framebuffers The framebuffers that the views are drawn on. They outlive the pipeline.
     */
    RenderPipeline(entt::registry& registry, GpuDevice& device, const AssetLibrary& assets, const RenderShaders& shaders, FramebufferStore& framebuffers);

    /**
     * \brief Draws a frame of the scene.
     * \param registry The registry of the scene, the same as in the constructor.
     */
    void Update(entt::registry& registry);

    /**
     * \brief Gives the scene as the GPU has it.
     * \return The scene, which lives as long as the pipeline.
     */
    [[nodiscard]] const GpuScene& GetGpuScene() const;

private:
    RenderContext _context;

    ScenePassSystem _scenePassSystem;

    ToneMappingSystem _toneMappingSystem;

    DebugPipeline _debugPipeline;

    MeshPickSystem _meshPickSystem;

    GpuTimer _gpuTimer;
};
