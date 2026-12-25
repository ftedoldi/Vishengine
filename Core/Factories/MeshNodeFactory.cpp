#include "MeshNodeFactory.h"

#include "Components/BoundingBox.h"
#include "Components/Material.h"
#include "Components/Mesh.h"
#include "Components/MeshNode.h"
#include "Components/Transforms/WorldTransform.h"
#include "DataStructures/Box.h"
#include "Core/TransformUtils.h"

#include <cassert>
#include <vector>

namespace MeshNodeFactory {

#pragma region Meshes

void AddMeshes(entt::registry& registry, const entt::entity entity, const MeshStore& meshes, const std::span<const MeshPart> parts) {
    assert(!parts.empty() && !registry.all_of<MeshNode>(entity));

    auto bounds{Box::Empty()};
    std::vector<entt::entity> meshEntities{};
    meshEntities.reserve(parts.size());
    for (const auto& [meshHandle, materialHandle] : parts) {
        const auto* const mesh{meshes.Get(meshHandle)};
        assert(mesh);
        bounds.Grow(mesh->Bounds);

        // Not part of the hierarchy: the world transform is the one of the node.
        const auto meshEntity{registry.create()};
        registry.emplace<MeshOwner>(meshEntity, entity);
        registry.emplace<WorldTransform>(meshEntity);
        registry.emplace<Mesh>(meshEntity, meshHandle);
        registry.emplace<Material>(meshEntity, materialHandle);
        meshEntities.push_back(meshEntity);
    }
    registry.emplace<MeshNode>(entity, std::move(meshEntities));
    registry.emplace_or_replace<BoundingBox>(entity, bounds);

    // Also when it already has a transform: it marks the node as changed, so that its meshes and its box are placed with it.
    TransformUtils::AddTransform(registry, entity);
}

void RemoveMeshes(entt::registry& registry, const entt::entity entity) {
    const auto* const node{registry.try_get<const MeshNode>(entity)};
    if (!node) {
        return;
    }
    // A copy: the node goes with the last of them.
    const auto meshEntities{node->Meshes};
    registry.remove<MeshNode>(entity);
    for (const auto meshEntity : meshEntities) {
        if (registry.valid(meshEntity)) {
            registry.destroy(meshEntity);
        }
    }
}

#pragma endregion

}
