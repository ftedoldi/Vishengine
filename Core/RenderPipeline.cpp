#include "RenderPipeline.h"

#include "Platform/Profiler.h"
#include "RenderingComponents/CameraBuffer.h"
#include "ScopedTimer.h"
#include "Systems/FramebufferSystem.h"
#include "Systems/ShadowPassSystem.h"

RenderPipeline::RenderPipeline(entt::registry& registry,
                               GpuDevice& device,
                               const AssetLibrary& assets,
                               const RenderShaders& shaders,
                               FramebufferStore& framebuffers)
    : _context{device, assets, shaders, framebuffers, {registry, device, assets.Meshes, assets.Materials}, CameraBuffer{device}},
      _scenePassSystem{device},
      _debugPassSystem{device, shaders},
      _meshPickSystem{device},
      _gpuTimer{device} {}

void RenderPipeline::Update(entt::registry& registry) {
    // Before drawing anything: resizing a framebuffer loses its contents.
    FramebufferSystem::Update(registry, _context);

    _gpuTimer.Begin();
    // Before every pass: the instances they draw. It reads Mesh, Material and WorldTransform of the entities that changed.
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
