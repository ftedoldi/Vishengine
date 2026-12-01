#include "EntityUtils.h"

#include "Components/MeshNode.h"
#include "Components/Relationship.h"

#include <algorithm>
#include <iterator>
#include <vector>

namespace EntityUtils {

namespace {

void CollectSubtree(const entt::registry& registry, const entt::entity entity, std::vector<entt::entity>& subtree) {
    // It may have been destroyed on its own.
    if (!registry.valid(entity)) {
        return;
    }
    subtree.push_back(entity);

    if (const auto* const meshNode{registry.try_get<MeshNode>(entity)}) {
        std::ranges::copy_if(meshNode->Meshes, std::back_inserter(subtree), [&registry](const entt::entity mesh) { return registry.valid(mesh); });
    }

    if (const auto* const relationship{registry.try_get<Relationship>(entity)}) {
        for (const auto child : relationship->Children) {
            CollectSubtree(registry, child, subtree);
        }
    }
}

}

void DestroyHierarchy(entt::registry& registry, const entt::entity entity) {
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

    registry.destroy(subtree.begin(), subtree.end());
}

}
