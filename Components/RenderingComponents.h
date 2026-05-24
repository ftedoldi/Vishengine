#pragma once

#include "entt/entt.hpp"

#include <bitset>
#include <vector>

enum class RenderLayer {
    SceneMeshes,
    ShadowCasters,
    //DebugBoxColliders,
    //DebugOctree,
    DebugFrustumIntersections,
};

enum class FramebufferID : uint32_t {
    Main,
    Shadow,
    FrustumDebugView,
};

enum class ShaderID : uint32_t {
    Standard,
    //Skybox = 1,
    FrustumDebug,
    Shadow,
};

struct LayersMask {
    std::bitset<32> Layers{};
};

struct RenderPass {
    ShaderID ShaderHandle{};

    LayersMask LayersMask{};
};

struct RenderTarget {
    FramebufferID FramebufferHandle{};

    // The viewpoint is the entity (camera, light, etc.) from which the scene is to be drawn.
    entt::entity Viewpoint{};

    std::vector<RenderPass> Passes{};
};

// This tag is used to define that a certain pass can have lights.
struct LitPassTag {};

struct RenderableTag {};