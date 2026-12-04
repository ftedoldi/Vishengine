#pragma once

#include "Editor/Components/SelectedTag.h"

#include <entt/entt.hpp>

// The editor supports a single selected entity, marked with SelectedTag.
namespace EditorSelection {

#pragma region Selecting

void Clear(entt::registry& registry);

void Select(entt::registry& registry, entt::entity entity);

#pragma endregion

#pragma region Queries

[[nodiscard]] entt::entity GetSelected(const entt::registry& registry);

[[nodiscard]] bool IsSelected(const entt::registry& registry, entt::entity entity);

#pragma endregion

}
