#include "RenderPipeline.h"

#include "Platform/Profiler.h"
#include "ScopedTimer.h"
#include "Systems/Rendering/FramebufferSystem.h"
#include "Systems/Rendering/ShadowPassSystem.h"

RenderPipeline::RenderPipeline(entt::registry& registry,
                               const AssetLibrary& assets,
                               const RenderShaders& shaders,
                               FramebufferStore& framebuffers)
    : _context{assets, shaders, framebuffers, {registry, assets.Meshes, assets.Materials}} {}

void RenderPipeline::Update(entt::registry& registry) {
    // Before drawing anything: resizing a framebuffer loses its contents.
    FramebufferSystem::Update(registry, _context);

    _gpuTimer.Begin();
    // Before every pass: the instances they draw. It reads Mesh, Material, WorldTransform and HiddenInLayers of the entities that changed.
    { PROFILE_SCOPE("GPU scene update");  _context.Scene.Update(); }
    { PROFILE_SCOPE("Shadow pass (CPU)"); ShadowPassSystem::Update(registry, _context); }
    // After Shadow: the shadow map.
    { PROFILE_SCOPE("Scene pass (CPU)");  _scenePassSystem.Update(registry, _context); }
    // After Scene: the lines are drawn over it. writes: DebugLines
    { PROFILE_SCOPE("Debug pass (CPU)");  _debugPassSystem.Update(registry, _context); }
    // writes: MeshPicking
    _meshPickSystem.Update(registry, _context);
    _gpuTimer.End();

    if (const auto gpuMilliseconds{_gpuTimer.GetLatestMilliseconds()}) {
        Profiler::Record("Renderer (GPU)", *gpuMilliseconds);
    }
}

const GpuScene& RenderPipeline::GetGpuScene() const {
    return _context.Scene;
}
