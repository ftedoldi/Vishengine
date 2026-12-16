#pragma once

#include "Debug/Systems/DebugPassSystem.h"
#include "RenderingComponents/RenderContext.h"

#include <entt/entt.hpp>

/**
 * @brief The debug part of the pipeline: the only place that knows the debug systems, and the order they run in. Run by
 * RenderPipeline after the passes of the game, over what they drew. See Docs/Debug.md.
 */
class DebugPipeline {
public:
    /**
     * @brief Makes the debug lines of the game, and draws the debug layers of every target.
     * @param registry Registry of the scene.
     * @param context What the passes of the game drew with, this frame.
     */
    void Update(entt::registry& registry, RenderContext& context);

private:
    DebugPassSystem _debugPassSystem{};
};
