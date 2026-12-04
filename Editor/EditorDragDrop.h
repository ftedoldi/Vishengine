#pragma once

#include <filesystem>
#include <optional>

// Drag and drop of assets between the editor panels.
namespace EditorDragDrop {

#pragma region Drag and drop

// Call right after an item: makes it a source that drags a model file.
void ModelSource(const std::filesystem::path& modelPath);

// Call right after an item: makes it accept model files. Returns the file in the frame in which it is dropped.
[[nodiscard]] std::optional<std::filesystem::path> AcceptModel();

#pragma endregion

}
