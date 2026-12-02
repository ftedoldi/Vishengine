#pragma once

#include "AssetStores/Handle.h"

#include "entt/entt.hpp"

#include <bitset>
#include <cstdint>
#include <initializer_list>
#include <utility>

class Framebuffer;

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

    [[nodiscard]] static RenderLayers Of(const std::initializer_list<RenderLayer> layers) {
        RenderLayers result{};
        for (const auto layer : layers) {
            result.Add(layer);
        }
        return result;
    }

    void Add(const RenderLayer layer) { Bits.set(std::to_underlying(layer)); }

    [[nodiscard]] bool Contains(const RenderLayer layer) const { return Bits.test(std::to_underlying(layer)); }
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
