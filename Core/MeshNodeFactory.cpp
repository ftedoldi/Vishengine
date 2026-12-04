#include "MeshNodeFactory.h"

#include "AssetStores/MeshStore.h"
#include "Components/BoundingBox.h"
#include "Components/Material.h"
#include "Components/Mesh.h"
#include "Components/MeshNode.h"
#include "Components/Transforms/WorldTransform.h"
#include "TransformUtils.h"

#include <glm/common.hpp>

#include <cassert>
#include <limits>
#include <vector>

namespace MeshNodeFactory {

void AddMeshes(entt::registry& registry, const entt::entity entity, const MeshStore& meshes, const std::span<const MeshPart> parts) {
    assert(!parts.empty() && !registry.all_of<MeshNode>(entity));

    Box bounds{glm::vec3{std::numeric_limits<float>::max()}, glm::vec3{std::numeric_limits<float>::lowest()}};
    std::vector<entt::entity> meshEntities{};
    meshEntities.reserve(parts.size());
    for (const auto& [shape, look] : parts) {
        const auto* const mesh{meshes.Get(shape)};
        assert(mesh);
        bounds = Box{glm::min(bounds.Min, mesh->Bounds.Min), glm::max(bounds.Max, mesh->Bounds.Max)};

        // Not part of the hierarchy: the world transform is the one of the node.
        const auto meshEntity{registry.create()};
        registry.emplace<MeshOwner>(meshEntity, entity);
        registry.emplace<WorldTransform>(meshEntity);
        registry.emplace<Mesh>(meshEntity, shape);
        registry.emplace<Material>(meshEntity, look);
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

}
