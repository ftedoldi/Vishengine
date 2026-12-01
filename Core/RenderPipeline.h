#pragma once

#include "Platform/GpuTimer.h"
#include "RenderingComponents/RenderContext.h"
#include "Systems/DebugPassSystem.h"
#include "Systems/MeshPickSystem.h"
#include "Systems/ScenePassSystem.h"

#include <entt/entt.hpp>

// The rendering part of the pipeline: the only place that knows the rendering systems, and the order they run in.
class RenderPipeline {
public:
    RenderPipeline(entt::registry& registry,
                   const MaterialController& materialController,
                   const MeshController& meshController,
                   const ShadersController& shadersController,
                   FramebuffersController& framebuffersController);

    void Update(entt::registry& registry);

    [[nodiscard]] const GpuScene& GetGpuScene() const { return _context.Scene; }

private:
    RenderContext _context;

    ScenePassSystem _scenePassSystem{};

    DebugPassSystem _debugPassSystem{};

    MeshPickSystem _meshPickSystem{};

    GpuTimer _gpuTimer{};
};
