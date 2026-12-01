#include "DestroyEventsSystem.h"

#include "Resources/TransformChanges.h"

void DestroyEventsSystem::Update(entt::registry& registry) {
    if (auto* const transformChanges{registry.ctx().find<TransformChanges>()}) {
        transformChanges->Entities.clear();
    }
}
