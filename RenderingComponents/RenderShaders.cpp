#include "RenderShaders.h"

RenderShaders::RenderShaders(const std::filesystem::path& folder, const std::filesystem::path& cullingShader)
    : Scene{folder / "Scene/vertex.glsl", folder / "Scene/fragment.glsl"},
      Shadow{folder / "Scene/ShadowVertex.glsl", folder / "Scene/EmptyFrag.glsl"},
      Culling{cullingShader.empty() ? folder / "Scene/CullInstances.glsl" : cullingShader},
      Picking{folder / "Scene/PickingVertex.glsl", folder / "Scene/PickingFragment.glsl"} {}
