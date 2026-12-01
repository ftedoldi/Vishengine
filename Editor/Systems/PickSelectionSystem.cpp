#include "PickSelectionSystem.h"

#include "Components/PickingComponents.h"
#include "Editor/EditorSelection.h"
#include "Editor/Resources/PendingSelection.h"

#include <utility>

void PickSelectionSystem::Update(entt::registry& registry) {
    auto* const pendingSelection{registry.ctx().find<PendingSelection>()};
    if (!pendingSelection || !registry.valid(pendingSelection->Request)) {
        return;
    }
    const auto* const result{registry.try_get<const PickResult>(pendingSelection->Request)};
    if (!result) {
        return;
    }

    const auto meshHit{result->Hit};
    const auto [request, boxHit]{std::exchange(*pendingSelection, {})};
    registry.destroy(request);

    const bool isMeshCloser{meshHit && (!boxHit || meshHit->Distance <= boxHit->Distance)};
    const auto& hit{isMeshCloser ? meshHit : boxHit};
    // Clicking on empty space clears the selection, and so does an entity destroyed since the click.
    if (hit) {
        EditorSelection::Select(registry, hit->Entity);
    } else {
        EditorSelection::Clear(registry);
    }
}
