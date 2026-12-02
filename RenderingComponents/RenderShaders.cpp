#include "RenderShaders.h"

RenderShaders::RenderShaders(const std::filesystem::path& folder, const std::filesystem::path& cullingShader)
    : Scene{folder / "vertex.glsl", folder / "fragment.glsl"},
      Shadow{folder / "ShadowVertex.glsl", folder / "EmptyFrag.glsl"},
      Culling{cullingShader.empty() ? folder / "CullInstances.glsl" : cullingShader},
      Picking{folder / "PickingVertex.glsl", folder / "PickingFragment.glsl"} {}
