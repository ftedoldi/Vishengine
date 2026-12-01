#pragma once

#include "Controllers/FramebuffersController.h"
#include "Controllers/MaterialController.h"
#include "Controllers/MeshController.h"
#include "Controllers/ShadersController.h"
#include "RenderingComponents/GpuScene.h"

#include <entt/entt.hpp>

// The GPU resources shared by the rendering systems. Nothing about the scene that is not in the registry.
struct RenderContext {
    const MaterialController& Materials;
    const ShadersController& Shaders;
    FramebuffersController& Framebuffers;

    GpuScene Scene;
};
