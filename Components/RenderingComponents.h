#pragma once

#include "AssetStores/Handle.h"

#include "entt/entt.hpp"

#include <bitset>
#include <cstdint>
#include <initializer_list>
#include <optional>
#include <string_view>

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

/**
 * @brief The layer whose enumerator is written as name, as in a model file.
 * @param name The name of an enumerator of RenderLayer, e.g. "DebugFrustumIntersections".
 * @return Nothing when no layer has that name.
 */
[[nodiscard]] std::optional<RenderLayer> FindRenderLayer(std::string_view name);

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

    // The layer DebugFrustumIntersections colors each mesh by whether the frustum of this entity keeps it. When null it is
    // the one that culls this target.
    entt::entity ShownCullingViewpoint{entt::null};

    RenderLayers Layers{};
};

// On a mesh node, or a mesh entity: the layers that do not draw its meshes, which the others draw. The ground of a forest, for
// one, is not colored by DebugFrustumIntersections: it is never culled, and would cover the image.
struct HiddenInLayers {
    RenderLayers Layers{};
};

// This tag is used to define that a certain target can have lights.
struct LitPassTag {};
