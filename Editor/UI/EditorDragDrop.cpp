#include "EditorDragDrop.h"

#include "EditorTheme.h"
#include "EditorWidgets.h"
#include "Platform/Paths.h"

#include "imgui.h"

#include <cstring>
#include <string_view>

namespace EditorDragDrop {

namespace {

// The payload is the path in UTF-8.
constexpr const char* ModelPayloadType{"VISHENGINE_MODEL"};

// The payload is the identifier.
constexpr const char* EntityPayloadType{"VISHENGINE_ENTITY"};

}

#pragma region Drag and drop

void ModelSource(const std::filesystem::path& modelPath) {
    if (!ImGui::BeginDragDropSource()) {
        return;
    }
    const auto path{Paths::ToUtf8(modelPath)};
    ImGui::SetDragDropPayload(ModelPayloadType, path.data(), path.size());

    // Preview following the cursor.
    EditorWidgets::InlineIcon(EditorWidgets::Icon::Model, EditorTheme::Colors::Mesh);
    ImGui::SameLine();
    ImGui::TextUnformatted(Paths::ToUtf8(modelPath.filename()).c_str());
    ImGui::EndDragDropSource();
}

std::optional<std::filesystem::path> AcceptModel() {
    std::optional<std::filesystem::path> modelPath{};
    if (ImGui::BeginDragDropTarget()) {
        if (const auto* const payload{ImGui::AcceptDragDropPayload(ModelPayloadType)}) {
            modelPath = Paths::FromUtf8(std::string_view{static_cast<const char*>(payload->Data), static_cast<std::size_t>(payload->DataSize)});
        }
        ImGui::EndDragDropTarget();
    }
    return modelPath;
}

void EntitySource(const entt::entity entity, const char* const name) {
    if (!ImGui::BeginDragDropSource()) {
        return;
    }
    ImGui::SetDragDropPayload(EntityPayloadType, &entity, sizeof(entity));

    // Preview following the cursor.
    EditorWidgets::InlineIcon(EditorWidgets::Icon::Entity, EditorTheme::Colors::Accent);
    ImGui::SameLine();
    ImGui::TextUnformatted(name);
    ImGui::EndDragDropSource();
}

std::optional<entt::entity> AcceptEntity() {
    std::optional<entt::entity> entity{};
    if (ImGui::BeginDragDropTarget()) {
        if (const auto* const payload{ImGui::AcceptDragDropPayload(EntityPayloadType)}) {
            entity.emplace();
            std::memcpy(&*entity, payload->Data, sizeof(*entity));
        }
        ImGui::EndDragDropTarget();
    }
    return entity;
}

#pragma endregion

}
