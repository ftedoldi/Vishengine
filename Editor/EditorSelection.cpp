#include "EditorSelection.h"

namespace EditorSelection {

#pragma region Selecting

void Clear(entt::registry& registry) {
    registry.clear<SelectedTag>();
}

void Select(entt::registry& registry, const entt::entity entity) {
    Clear(registry);
    if (registry.valid(entity)) {
        registry.emplace<SelectedTag>(entity);
    }
}

#pragma endregion

#pragma region Queries

entt::entity GetSelected(const entt::registry& registry) {
    const auto view{registry.view<SelectedTag>()};
    return view.empty() ? entt::null : view.front();
}

bool IsSelected(const entt::registry& registry, const entt::entity entity) {
    return registry.all_of<SelectedTag>(entity);
}

#pragma endregion

}
