#pragma once

#include "AssetStores/Handle.h"
#include "AssetStores/MaterialAsset.h"
#include "AssetStores/MeshAsset.h"
#include "AssetStores/MeshStore.h"

#include <entt/entt.hpp>

#include <span>

/**
 * \brief The only place that knows which components a visible object is made of, whether it comes from a model or from
 *  code.
 */
namespace MeshNodeFactory {

/**
 * \brief One of the meshes of a node, with its material.
 */
struct MeshPart {
    Handle<MeshAsset> Mesh{};

    Handle<MaterialAsset> Material{};
};

#pragma region Meshes

/**
 * \brief Makes an entity a node drawn with some meshes, with a box that contains them all. The meshes follow it from
 *  the next update of the transforms.
 * \param registry The registry of the scene.
 * \param entity The entity to draw, which is not a mesh node yet. One without a transform gets one at the origin,
 *  without a parent.
 * \param meshes The store that has the meshes.
 * \param parts The meshes of the node and their materials, at least one.
 */
void AddMeshes(entt::registry& registry, entt::entity entity, const MeshStore& meshes, std::span<const MeshPart> parts);

/**
 * \brief Takes the meshes of a node away. It keeps its transform, its box and its place in the hierarchy.
 * \param registry The registry of the scene.
 * \param entity The node. Nothing happens to an entity that is not a mesh node.
 */
void RemoveMeshes(entt::registry& registry, entt::entity entity);

#pragma endregion

}
