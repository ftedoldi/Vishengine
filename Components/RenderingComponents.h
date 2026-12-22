#pragma once

#include "AssetStores/Handle.h"
#include "Platform/Gpu/Framebuffer.h"

#include "entt/entt.hpp"

#include <bitset>
#include <cstdint>
#include <initializer_list>

// What can be drawn: each layer is drawn by a system.
enum class RenderLayer : uint8_t {
    SceneMeshes,
    ShadowCasters,
    //DebugBoxColliders,
    //DebugOctree,
    DebugFrustumIntersections,
    DebugLines,
};

struct RenderLayers {
    std::bitset<32> Bits{};

    [[nodiscard]] static RenderLayers Of(std::initializer_list<RenderLayer> layers);

#pragma region Layers

    void Add(RenderLayer layer);

    [[nodiscard]] bool Contains(RenderLayer layer) const;

#pragma endregion
};

// An image of the scene to be drawn in every frame.
struct RenderTarget {
    Handle<Framebuffer> Output{};

    // The viewpoint is the entity (camera, light, etc.) from which the scene is to be drawn.
    entt::entity Viewpoint{entt::null};

    // Only the meshes in the frustum of this entity are drawn. When null it is the Viewpoint; a different one shows from
    // outside what it culls.
    entt::entity CullingViewpoint{entt::null};

    RenderLayers Layers{};
};

// This tag is used to define that a certain target can have lights.
struct LitPassTag {};
