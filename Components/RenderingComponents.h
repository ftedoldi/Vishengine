#pragma once

#include "AssetStores/Handle.h"
#include "Platform/Gpu/Framebuffer.h"

#include "entt/entt.hpp"

#include <bitset>
#include <cstdint>
#include <initializer_list>

/**
 * \brief What a view can show. Each layer is drawn on its own.
 */
enum class RenderLayer : uint8_t {
    SceneMeshes,
    ShadowCasters,
    //DebugBoxColliders,
    //DebugOctree,
    DebugFrustumIntersections,
    DebugLines,
};

/**
 * \brief The set of the layers that a view shows.
 */
struct RenderLayers {
    std::bitset<32> Bits{};

    /**
     * \brief Makes a set of layers.
     * \param layers The layers in the set.
     * \return The set.
     */
    [[nodiscard]] static RenderLayers Of(std::initializer_list<RenderLayer> layers);

#pragma region Layers

    /**
     * \brief Adds a layer to the set. One that is there already changes nothing.
     * \param layer The layer to add.
     */
    void Add(RenderLayer layer);

    /**
     * \brief Tells whether a layer is in the set.
     * \param layer The layer to look for.
     * \return Whether the layer is in the set.
     */
    [[nodiscard]] bool Contains(RenderLayer layer) const;

#pragma endregion
};

/**
 * \brief An image of the scene that is drawn in every frame.
 */
struct RenderTarget {
    Handle<Framebuffer> Output{};

    /**
     * \brief The entity the scene is seen from: a camera, a light.
     */
    entt::entity Viewpoint{entt::null};

    /**
     * \brief The entity whose frustum chooses what is drawn, the viewpoint when null. Another one shows from outside
     *  what it leaves out.
     */
    entt::entity CullingViewpoint{entt::null};

    RenderLayers Layers{};
};

/**
 * \brief Marks a target whose scene is lit.
 */
struct LitPassTag {};
