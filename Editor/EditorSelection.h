#pragma once

#include "Editor/Components/SelectedTag.h"

#include <entt/entt.hpp>

/**
 * \brief What is selected in the editor: one entity, or none.
 */
namespace EditorSelection {

#pragma region Selecting

/**
 * \brief Selects nothing.
 * \param registry The registry of the scene.
 */
void Clear(entt::registry& registry);

/**
 * \brief Selects an entity instead of the one that is selected.
 * \param registry The registry of the scene.
 * \param entity The entity to select. With one that does not exist, nothing is selected.
 */
void Select(entt::registry& registry, entt::entity entity);

#pragma endregion

#pragma region Queries

/**
 * \brief Tells what is selected.
 * \param registry The registry of the scene.
 * \return The selected entity, null when there is none.
 */
[[nodiscard]] entt::entity GetSelected(const entt::registry& registry);

/**
 * \brief Tells whether an entity is the selected one.
 * \param registry The registry of the scene.
 * \param entity The entity to look at.
 * \return Whether the entity is selected.
 */
[[nodiscard]] bool IsSelected(const entt::registry& registry, entt::entity entity);

#pragma endregion

}
