#include "PickSelectionSystem.h"

#include "Editor/EditorSelection.h"
#include "Editor/Resources/PendingSelection.h"
#include "Resources/MeshPicking.h"

#include <utility>

void PickSelectionSystem::Update(entt::registry& registry) {
    auto* const meshPicking{registry.ctx().find<MeshPicking>()};
    auto* const pendingSelection{registry.ctx().find<PendingSelection>()};
    if (!meshPicking || !pendingSelection || !meshPicking->Result) {
        return;
    }

    const auto meshHit{std::exchange(meshPicking->Result, std::nullopt)->Hit};
    const auto boxHit{std::exchange(pendingSelection->BoxHit, std::nullopt)};

    const bool isMeshCloser{meshHit && (!boxHit || meshHit->Distance <= boxHit->Distance)};
    const auto& hit{isMeshCloser ? meshHit : boxHit};
    // Clicking on empty space clears the selection, and so does an entity destroyed since the click.
    if (hit) {
        EditorSelection::Select(registry, hit->Entity);
    } else {
        EditorSelection::Clear(registry);
    }
}
