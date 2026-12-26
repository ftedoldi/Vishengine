#pragma once

#include "AssetStores/Handle.h"
#include "Platform/Gpu/Framebuffer.h"

#include "entt/entt.hpp"

#include <bitset>
#include <cstdint>
#include <initializer_list>
#include <optional>
#include <string_view>

/**
 * \brief What a view can show. Each layer is drawn on its own.
 */
enum class RenderLayer : uint8_t {
    SceneMeshes,
    ShadowCasters,
    //DebugBoxColliders,
    //DebugOctree,

    /**
     * \brief The meshes colored by whether the culling keeps them.
     */
    Culling,
    DebugLines,

    /**
     * \brief What is behind the scene. A view without it has a plain background, and the light of the sky all the same.
     */
    Sky,
};

/**
 * \brief Finds the layer with a name, as a model file writes it.
 * \param name The name of an enumerator of RenderLayer, such as "ShadowCasters". The names that a layer had before
 *  are known too.
 * \return The layer, or nothing when none has that name.
 */
[[nodiscard]] std::optional<RenderLayer> FindRenderLayer(std::string_view name);

/**
 * \brief A set of layers.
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
 * \brief A view of the scene, which is drawn in every frame: from where, which layers, and on what.
 */
struct View {
    Handle<Framebuffer> Output{};

    /**
     * \brief The entity the scene is seen from: a camera, a light. Only what is in its frustum is drawn.
     */
    entt::entity Viewpoint{entt::null};

    RenderLayers Layers{};
};

/**
 * \brief On a mesh node or a mesh entity: the layers that do not draw its meshes, such as the culling view for the
 *  ground, which is never culled and would cover the image.
 */
struct HiddenInLayers {
    RenderLayers Layers{};
};
