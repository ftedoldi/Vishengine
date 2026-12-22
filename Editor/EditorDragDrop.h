#pragma once

#include <filesystem>
#include <optional>

/**
 * \brief Drag and drop of the assets between the panels of the editor.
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

#pragma endregion

}
