#include "RenderPipeline.h"

#include "Platform/Profiler.h"
#include "Rendering/CameraBuffer.h"
#include "Rendering/SceneTargets.h"
#include "ScopedTimer.h"
#include "Systems/Rendering/DepthPrepassSystem.h"
#include "Systems/Rendering/FramebufferSystem.h"
#include "Systems/Rendering/ShadowPassSystem.h"

RenderPipeline::RenderPipeline(entt::registry& registry,
                               GpuDevice& device,
                               const AssetLibrary& assets,
                               const PipelineSet& pipelines,
                               FramebufferStore& framebuffers)
    : _context{device, assets, pipelines, framebuffers, {registry, device, assets.Meshes, assets.Materials}, CameraBuffer{device}, SceneTargets{device}},
      _scenePassSystem{device},
      _toneMappingSystem{device},
      _debugPipeline{device, pipelines},
      _meshPickSystem{device},
      _gpuTimer{device} {}

void RenderPipeline::Update(entt::registry& registry) {
    // Before drawing anything: resizing a framebuffer loses its contents.
    FramebufferSystem::Update(registry, _context);

    _gpuTimer.Begin();
    // Before every pass: the instances they draw. It reads Mesh, Material, WorldTransform and HiddenInLayers of the entities that changed, and
    // InstancedMeshes.
    { PROFILE_SCOPE("GPU scene update");  _context.Scene.Update(_context.Pipelines.Instancing); }
    { PROFILE_SCOPE("Shadow pass (CPU)"); ShadowPassSystem::Update(registry, _context); }
    { PROFILE_SCOPE("Depth prepass (CPU)"); DepthPrepassSystem::Update(registry, _context); }
    // After Shadow: the shadow maps. After Depth prepass: only what it drew is lit.
    { PROFILE_SCOPE("Scene pass (CPU)");  _scenePassSystem.Update(registry, _context); }
    // After Scene: the light of the views. Before Debug: its colors are not exposed.
    { PROFILE_SCOPE("Tone mapping (CPU)"); _toneMappingSystem.Update(registry, _context); }
    // After the passes of the game: the debug layers are drawn over their images.
    _debugPipeline.Update(registry, _context);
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
