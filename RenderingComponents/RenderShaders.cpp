#include "RenderShaders.h"

RenderShaders::RenderShaders(const std::filesystem::path& folder, const std::filesystem::path& cullingShader)
    : Scene{(folder / "vertex.glsl").string(), (folder / "fragment.glsl").string()},
      Shadow{(folder / "ShadowVertex.glsl").string(), (folder / "EmptyFrag.glsl").string()},
      Culling{(cullingShader.empty() ? folder / "CullInstances.glsl" : cullingShader).string()},
      Picking{(folder / "PickingVertex.glsl").string(), (folder / "PickingFragment.glsl").string()} {}
