#include "DestroyEventsSystem.h"

#include "Events/WindowEvents.h"
#include "Resources/TransformChanges.h"

void DestroyEventsSystem::Update(entt::registry& registry) {
    const auto mousePresses{registry.view<WindowsEvents::MousePressedEvent>()};
    registry.destroy(mousePresses.begin(), mousePresses.end());

    if (auto* const transformChanges{registry.ctx().find<TransformChanges>()}) {
        transformChanges->Entities.clear();
    }
}
