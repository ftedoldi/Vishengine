#pragma once

#include "AssetStores/Handle.h"
#include "AssetStores/MaterialAsset.h"
#include "AssetStores/MeshAsset.h"
#include "AssetStores/MeshStore.h"

#include <entt/entt.hpp>

#include <span>

// The only place that knows which components a visible object is made of: a node in the hierarchy, with a transform and a box,
// and the mesh entities that draw it (see MeshNode). The models are loaded with it, and the scenes made from code too.
namespace MeshNodeFactory {

// One of the meshes of a node, with what it looks like.
struct MeshPart {
    Handle<MeshAsset> Shape{};

    Handle<MaterialAsset> Look{};
};

#pragma region Meshes

// Makes entity a node drawn with parts, whose meshes must be in meshes: adds a mesh entity for each of them, and the box that
// contains them all. An entity that already has a transform keeps it, and its parent; the others get one at the origin and without
// parent (see TransformUtils::AddTransform). The meshes follow the node from the next update of TransformSystem.
// The entity must not be a mesh node yet.
void AddMeshes(entt::registry& registry, entt::entity entity, const MeshStore& meshes, std::span<const MeshPart> parts);

// Takes the meshes of a node away: its mesh entities are destroyed, and it is no longer a mesh node. It keeps its transform, its
// box and its place in the hierarchy. Nothing happens to an entity that is not a mesh node.
void RemoveMeshes(entt::registry& registry, entt::entity entity);

#pragma endregion

}
