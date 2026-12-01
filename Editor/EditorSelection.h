#pragma once

#include "Editor/Components/SelectedTag.h"

#include <entt/entt.hpp>

// The editor supports a single selected entity, marked with SelectedTag.
namespace EditorSelection {

inline void Clear(entt::registry& registry) {
    registry.clear<SelectedTag>();
}

inline void Select(entt::registry& registry, const entt::entity entity) {
    Clear(registry);
    if (registry.valid(entity)) {
        registry.emplace<SelectedTag>(entity);
    }
}

[[nodiscard]] inline entt::entity GetSelected(const entt::registry& registry) {
    const auto view{registry.view<SelectedTag>()};
    return view.empty() ? entt::null : view.front();
}

[[nodiscard]] inline bool IsSelected(const entt::registry& registry, const entt::entity entity) {
    return registry.all_of<SelectedTag>(entity);
}

}
