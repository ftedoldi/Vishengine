#pragma once

#include "Debug/Systems/DebugPassSystem.h"
#include "Platform/Gpu/GpuDevice.h"
#include "RenderingComponents/RenderContext.h"
#include "RenderingComponents/RenderShaders.h"

#include <entt/entt.hpp>

/**
 * \brief Draws what helps to debug: the only one that knows the debug systems, and in which order they run. See
 *  Docs/Rendering.md.
 */
class DebugPipeline {
public:
    /**
     * \brief Makes the pipeline.
     * \param device The GPU device. It outlives the pipeline.
     * \param shaders The pipelines to draw with. They outlive the pipeline.
     */
    DebugPipeline(GpuDevice& device, const RenderShaders& shaders);

    /**
     * \brief Makes the debug lines, and draws the debug layers of every target over its image.
     * \param registry The registry of the scene.
     * \param context What the rendering systems share, after they drew the scene of this frame.
     */
    void Update(entt::registry& registry, RenderContext& context);

private:
    DebugPassSystem _debugPassSystem;
};
