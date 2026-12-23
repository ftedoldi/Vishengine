#pragma once

#include <entt/entt.hpp>

#include <filesystem>
#include <optional>

/**
 * \brief Drag and drop of the assets and of the entities between the panels of the editor.
 */
namespace EditorDragDrop {

#pragma region Drag and drop

/**
 * \brief Lets the user drag a model file from an item of ImGui. Called right after the item.
 * \param modelPath The file of the model.
 */
void ModelSource(const std::filesystem::path& modelPath);

/**
 * \brief Lets the user drop a model file on an item of ImGui. Called right after the item.
 * \return The file, in the frame in which it is dropped. Nothing in the others.
 */
[[nodiscard]] std::optional<std::filesystem::path> AcceptModel();

/**
 * \brief Lets the user drag an entity from an item of ImGui. Called right after the item.
 * \param entity The entity.
 * \param name What is shown while it is dragged.
 */
void EntitySource(entt::entity entity, const char* name);

/**
 * \brief Lets the user drop an entity on an item of ImGui. Called right after the item.
 * \return The entity, in the frame in which it is dropped. Nothing in the others.
 */
[[nodiscard]] std::optional<entt::entity> AcceptEntity();

#pragma endregion

}
