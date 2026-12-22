#pragma once

#include "AssetStores/AssetLibrary.h"
#include "Platform/Gpu/GpuDevice.h"
#include "Platform/Gpu/GpuTimer.h"
#include "RenderingComponents/FramebufferStore.h"
#include "RenderingComponents/GpuScene.h"
#include "RenderingComponents/RenderContext.h"
#include "RenderingComponents/RenderShaders.h"
#include "Systems/DebugPassSystem.h"
#include "Systems/MeshPickSystem.h"
#include "Systems/ScenePassSystem.h"

#include <entt/entt.hpp>

/// @brief The rendering systems, and the order they run in: nothing else knows them.
class RenderPipeline {
public:
    /// @brief What it is given outlives it.
    RenderPipeline(entt::registry& registry, GpuDevice& device, const AssetLibrary& assets, const RenderShaders& shaders, FramebufferStore& framebuffers);

    /// @brief Draws a frame of the scene.
    void Update(entt::registry& registry);

    [[nodiscard]] const GpuScene& GetGpuScene() const;

private:
    RenderContext _context;

    ScenePassSystem _scenePassSystem;

    DebugPassSystem _debugPassSystem;

    MeshPickSystem _meshPickSystem;

    GpuTimer _gpuTimer;
};
