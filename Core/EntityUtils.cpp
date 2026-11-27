#include "EntityUtils.h"

#include "Components/MeshNode.h"
#include "Components/Relationship.h"
#include "Events/GameEvents.h"

#include <algorithm>
#include <vector>

namespace EntityUtils {

namespace {

void CollectSubtree(const entt::registry& registry, const entt::entity entity, std::vector<entt::entity>& subtree) {
    subtree.push_back(entity);

    if (const auto* const meshNode{registry.try_get<MeshNode>(entity)}) {
        subtree.insert(subtree.end(), meshNode->Meshes.begin(), meshNode->Meshes.end());
    }

    if (const auto* const relationship{registry.try_get<Relationship>(entity)}) {
        for (const auto child : relationship->Children) {
            CollectSubtree(registry, child, subtree);
        }
    }
}

}

void DestroyHierarchy(entt::registry& registry, entt::dispatcher& dispatcher, const entt::entity entity) {
    if (!registry.valid(entity)) {
        return;
    }

    // Detach from the parent, so it does not keep a dangling child.
    if (const auto* const relationship{registry.try_get<Relationship>(entity)};
        relationship && relationship->Parent != entt::null && registry.valid(relationship->Parent)) {
        if (auto* const parentRelationship{registry.try_get<Relationship>(relationship->Parent)}) {
            std::erase(parentRelationship->Children, entity);
        }
    }

    std::vector<entt::entity> subtree{};
    CollectSubtree(registry, entity, subtree);

    for (const auto subtreeEntity : subtree) {
        dispatcher.trigger<GameEvents::EntityBeginDeletion>({subtreeEntity});
    }

    registry.destroy(subtree.begin(), subtree.end());
}

}
