#pragma once

#include "Shaders/Shader.h"

#include <filesystem>

// The shaders of the rendering systems.
struct RenderShaders {
    // folder: where the shaders are. cullingShader: to use another one, instead of the one in the folder.
    explicit RenderShaders(const std::filesystem::path& folder, const std::filesystem::path& cullingShader = {});

    Shader Scene;
    Shader Shadow;
    // Compute shader.
    Shader Culling;
    Shader Picking;
};
