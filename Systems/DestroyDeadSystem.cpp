#include "DestroyDeadSystem.h"

#include "Components/DeadTag.h"
#include "Core/EntityUtils.h"

#include <vector>

void DestroyDeadSystem::Update(entt::registry& registry) {
    const auto view{registry.view<const DeadTag>()};
    // A copy: an entity can be in the subtree of another one.
    const std::vector<entt::entity> deadEntities{view.begin(), view.end()};
    for (const auto entity : deadEntities) {
        EntityUtils::DestroyHierarchy(registry, entity);
    }
}
