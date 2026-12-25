#pragma once

#include "Debug/Systems/DebugPassSystem.h"
#include "Platform/Gpu/GpuDevice.h"
#include "Rendering/RenderContext.h"
#include "Rendering/PipelineSet.h"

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
     * \param pipelines The pipelines of the GPU to draw with. They outlive this object.
     */
    DebugPipeline(GpuDevice& device, const PipelineSet& pipelines);

    /**
     * \brief Makes the debug lines, and draws the debug layers of every view over its image.
     * \param registry The registry of the scene.
     * \param context What the rendering systems share, after they drew the scene of this frame.
     */
    void Update(entt::registry& registry, RenderContext& context);

private:
    DebugPassSystem _debugPassSystem;
};
