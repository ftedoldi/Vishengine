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
    DebugPickingRay,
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
    // Compute shader.
    InstanceCulling,
    Picking,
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
    entt::entity Viewpoint{entt::null};

    // Only the meshes in the frustum of this entity are drawn. When null it is the Viewpoint; a different one shows from
    // outside what it culls.
    entt::entity CullingViewpoint{entt::null};

    std::vector<RenderPass> Passes{};
};

// This tag is used to define that a certain pass can have lights.
struct LitPassTag {};
