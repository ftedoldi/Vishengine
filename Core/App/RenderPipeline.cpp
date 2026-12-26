#include "RenderPipeline.h"

#include "Rendering/CameraBuffer.h"
#include "Rendering/DepthPyramids.h"
#include "Rendering/SceneTargets.h"
#include "Rendering/Sky.h"
#include "ScopedTimer.h"
#include "Systems/Rendering/DepthPrepassSystem.h"
#include "Systems/Rendering/FramebufferSystem.h"
#include "Systems/Rendering/ShadowPassSystem.h"
#include "Systems/Rendering/SkySystem.h"

RenderPipeline::RenderPipeline(entt::registry& registry,
                               GpuDevice& device,
                               const AssetLibrary& assets,
                               const PipelineSet& pipelines,
                               FramebufferStore& framebuffers)
    : _context{device, assets, pipelines, framebuffers, {registry, device, assets.Meshes, assets.Materials}, CameraBuffer{device}, SceneTargets{device},
               DepthPyramids{device}, Sky{device}},
      _scenePassSystem{device},
      _toneMappingSystem{device},
      _debugPipeline{device, pipelines},
      _meshPickSystem{device},
      _gpuProfiler{device} {}

void RenderPipeline::Update(entt::registry& registry) {
    // Before drawing anything: resizing a framebuffer loses its contents.
    FramebufferSystem::Update(registry, _context);

    const auto all{_gpuProfiler.Measure("Renderer (GPU)")};
    // Before every pass: the instances they draw. It reads Mesh, Material, WorldTransform and HiddenInLayers of the entities that changed, and
    // InstancedMeshes.
    { PROFILE_SCOPE("GPU scene update"); _context.Scene.Update(_context.Pipelines.Instancing); }
    {
        PROFILE_SCOPE("Shadow pass (CPU)");
        const auto pass{_gpuProfiler.Measure("Shadow pass (GPU)")};
        ShadowPassSystem::Update(registry, _context);
    }
    {
        PROFILE_SCOPE("Depth prepass (CPU)");
        const auto pass{_gpuProfiler.Measure("Depth prepass (GPU)")};
        DepthPrepassSystem::Update(registry, _context);
    }
    {
        PROFILE_SCOPE("Sky (CPU)");
        const auto pass{_gpuProfiler.Measure("Sky (GPU)")};
        SkySystem::Update(registry, _context);
    }
    // After Shadow: the shadow maps. After Depth prepass: only what it drew is lit. After Sky: the light that comes from it.
    {
        PROFILE_SCOPE("Scene pass (CPU)");
        const auto pass{_gpuProfiler.Measure("Scene pass (GPU)")};
        _scenePassSystem.Update(registry, _context);
    }
    // After Scene: the light of the views. Before Debug: its colors are not exposed.
    {
        PROFILE_SCOPE("Tone mapping (CPU)");
        const auto pass{_gpuProfiler.Measure("Tone mapping (GPU)")};
        _toneMappingSystem.Update(registry, _context);
    }
    // After the passes of the game: the debug layers are drawn over their images.
    {
        const auto pass{_gpuProfiler.Measure("Debug pass (GPU)")};
        _debugPipeline.Update(registry, _context);
    }
    // writes: MeshPicking
    _meshPickSystem.Update(registry, _context);
}

const GpuScene& RenderPipeline::GetGpuScene() const {
    return _context.Scene;
}
