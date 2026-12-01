#include "RenderPipeline.h"

#include "Platform/Profiler.h"
#include "ScopedTimer.h"
#include "Systems/FramebufferSystem.h"
#include "Systems/GpuSceneSystem.h"
#include "Systems/ShadowPassSystem.h"

RenderPipeline::RenderPipeline(entt::registry& registry,
                               const MaterialController& materialController,
                               const MeshController& meshController,
                               const ShadersController& shadersController,
                               FramebuffersController& framebuffersController)
    : _context{materialController, shadersController, framebuffersController, {registry, meshController, materialController}} {}

void RenderPipeline::Update(entt::registry& registry) {
    // Before drawing anything: resizing a framebuffer loses its contents.
    FramebufferSystem::Update(registry, _context);

    _gpuTimer.Begin();
    // Before every pass: the instances they draw.
    { PROFILE_SCOPE("GPU scene update");  GpuSceneSystem::Update(_context); }
    { PROFILE_SCOPE("Shadow pass (CPU)"); ShadowPassSystem::Update(registry, _context); }
    // After Shadow: the shadow map.
    { PROFILE_SCOPE("Scene pass (CPU)");  _scenePassSystem.Update(registry, _context); }
    // After Scene: the lines are drawn over it.
    { PROFILE_SCOPE("Debug pass (CPU)");  _debugPassSystem.Update(registry, _context); }
    // writes: PickResult
    _meshPickSystem.Update(registry, _context);
    _gpuTimer.End();

    if (const auto gpuMilliseconds{_gpuTimer.GetLatestMilliseconds()}) {
        Profiler::Record("Renderer (GPU)", *gpuMilliseconds);
    }
}
