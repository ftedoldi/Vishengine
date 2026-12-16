#include "DebugPipeline.h"

#include "ScopedTimer.h"

void DebugPipeline::Update(entt::registry& registry, RenderContext& context) {
    // Over the image of the scene. writes: DebugLines, CullingCounts
    { PROFILE_SCOPE("Debug pass (CPU)"); _debugPassSystem.Update(registry, context); }
}
