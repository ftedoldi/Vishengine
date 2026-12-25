#include "RenderPipeline.h"

#include "Platform/Profiler.h"
#include "RenderingComponents/CameraBuffer.h"
#include "RenderingComponents/SceneTargets.h"
#include "ScopedTimer.h"
#include "Systems/Rendering/FramebufferSystem.h"
#include "Systems/Rendering/ShadowPassSystem.h"

RenderPipeline::RenderPipeline(entt::registry& registry,
                               GpuDevice& device,
                               const AssetLibrary& assets,
                               const RenderShaders& shaders,
                               FramebufferStore& framebuffers)
    : _context{device, assets, shaders, framebuffers, {registry, device, assets.Meshes, assets.Materials}, CameraBuffer{device}, SceneTargets{device}},
      _scenePassSystem{device},
      _toneMappingSystem{device},
      _debugPipeline{device, shaders},
      _meshPickSystem{device},
      _gpuTimer{device} {}

void RenderPipeline::Update(entt::registry& registry) {
    // Before drawing anything: resizing a framebuffer loses its contents.
    FramebufferSystem::Update(registry, _context);

    _gpuTimer.Begin();
    // Before every pass: the instances they draw. It reads Mesh, Material, WorldTransform and HiddenInLayers of the entities that changed, and
    // InstancedMeshes.
    { PROFILE_SCOPE("GPU scene update");  _context.Scene.Update(_context.Shaders.Instancing); }
    { PROFILE_SCOPE("Shadow pass (CPU)"); ShadowPassSystem::Update(registry, _context); }
    // After Shadow: the shadow maps.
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
