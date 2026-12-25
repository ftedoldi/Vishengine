#include "DebugPipeline.h"

#include "Debug/Systems/PhysicsDebugSystem.h"
#include "ScopedTimer.h"

DebugPipeline::DebugPipeline(GpuDevice& device, const PipelineSet& pipelines) : _debugPassSystem{device, pipelines} {}

void DebugPipeline::Update(entt::registry& registry, RenderContext& context) {
    // Of the last update of the physics. reads: PhysicsState, PhysicsColliders, PhysicsEffectsState, DebugShowFlags.
    // writes: DebugLines, ParticleLines
    { PROFILE_SCOPE("Physics debug"); PhysicsDebugSystem::Update(registry); }
    // After Physics debug: DebugLines, ParticleLines. Over the image of the scene. writes: DebugLines, CullingCounts
    { PROFILE_SCOPE("Debug pass (CPU)"); _debugPassSystem.Update(registry, context); }
}
