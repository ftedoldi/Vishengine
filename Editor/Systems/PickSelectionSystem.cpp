#include "PickSelectionSystem.h"

#include "Components/PickingComponents.h"
#include "Editor/Components/SelectionPicking.h"
#include "Editor/EditorSelection.h"

void PickSelectionSystem::Update(entt::registry& registry) {
    registry.view<const SelectionPick, const PickResult>().each([&registry](const entt::entity request, const SelectionPick& pick, const PickResult& result) {
        const bool isMeshCloser{result.Hit && (!pick.BoxHit || result.Hit->Distance <= pick.BoxHit->Distance)};
        const auto& hit{isMeshCloser ? result.Hit : pick.BoxHit};
        // Clicking on empty space clears the selection, and so does an entity destroyed since the click.
        if (hit) {
            EditorSelection::Select(registry, hit->Entity);
        } else {
            EditorSelection::Clear(registry);
        }
        registry.destroy(request);
    });
}
