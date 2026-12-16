#pragma once

#include "Debug/DebugPipeline.h"
#include "Platform/GpuTimer.h"
#include "RenderingComponents/RenderContext.h"
#include "Systems/Rendering/MeshPickSystem.h"
#include "Systems/Rendering/ScenePassSystem.h"

#include <entt/entt.hpp>

// The rendering part of the pipeline: the only place that knows the rendering systems, and the order they run in. The debug
// layers are drawn after them by the DebugPipeline.
class RenderPipeline {
public:
    RenderPipeline(entt::registry& registry,
                   const AssetLibrary& assets,
                   const RenderShaders& shaders,
                   FramebufferStore& framebuffers);

    void Update(entt::registry& registry);

    [[nodiscard]] const GpuScene& GetGpuScene() const;

private:
    RenderContext _context;

    ScenePassSystem _scenePassSystem{};

    DebugPipeline _debugPipeline{};

    MeshPickSystem _meshPickSystem{};

    GpuTimer _gpuTimer{};
};
