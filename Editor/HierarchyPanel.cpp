#include "HierarchyPanel.h"

#include "Components/BoundingBox.h"
#include "Components/Camera/Camera.h"
#include "Components/Lights/DirectionalLight.h"
#include "Components/Lights/PointLight.h"
#include "Components/MeshNode.h"
#include "Components/Name.h"
#include "Components/Relationship.h"
#include "Components/Transforms/RelativeTransform.h"
#include "Components/Transforms/TransformDirtyFlag.h"
#include "Components/Transforms/WorldTransform.h"
#include "Core/EntityUtils.h"
#include "Core/LightFactory.h"
#include "EditorSelection.h"
#include "EditorTheme.h"
#include "EditorWidgets.h"

#include "imgui.h"

#include <algorithm>
#include <format>
#include <string>

namespace {

using EditorWidgets::Icon;

// Entities shown in the tree. Cameras and the mesh entities owned by mesh nodes are engine internals.
bool IsDisplayable(const entt::registry& registry, const entt::entity entity) {
    if (!registry.valid(entity) || registry.all_of<Camera>(entity)) {
        return false;
    }
    return registry.any_of<Name, MeshNode, PointLight, DirectionalLight>(entity);
}

std::string GetDisplayName(const entt::registry& registry, const entt::entity entity) {
    if (const auto* const name{registry.try_get<Name>(entity)}; name && !name->Value.empty()) {
        return name->Value;
    }
    if (registry.all_of<PointLight>(entity)) {
        return "Point Light";
    }
    if (registry.all_of<DirectionalLight>(entity)) {
        return "Directional Light";
    }
    return std::format("Entity {}", entt::to_integral(entity));
}

std::pair<Icon, ImVec4> GetIcon(const entt::registry& registry, const entt::entity entity) {
    if (registry.all_of<DirectionalLight>(entity)) {
        return {Icon::DirectionalLight, EditorTheme::Colors::Light};
    }
    if (registry.all_of<PointLight>(entity)) {
        return {Icon::PointLight, EditorTheme::Colors::Light};
    }
    if (registry.all_of<MeshNode>(entity)) {
        return {Icon::Mesh, EditorTheme::Colors::Mesh};
    }
    return {Icon::Entity, EditorTheme::Colors::TextMuted};
}

std::vector<entt::entity> GetDisplayableChildren(const entt::registry& registry, const entt::entity entity) {
    std::vector<entt::entity> children{};
    if (const auto* const relationship{registry.try_get<Relationship>(entity)}) {
        for (const auto child : relationship->Children) {
            if (IsDisplayable(registry, child)) {
                children.push_back(child);
            }
        }
    }
    return children;
}

// Every displayable entity, in a stable order (the order of EnTT pools changes when entities are destroyed).
std::vector<entt::entity> CollectDisplayableEntities(const entt::registry& registry) {
    std::vector<entt::entity> entities{};
    const auto collect{[&](const auto& view) {
        for (const auto entity : view) {
            if (IsDisplayable(registry, entity)) {
                entities.push_back(entity);
            }
        }
    }};
    collect(registry.view<Name>());
    collect(registry.view<MeshNode>());
    collect(registry.view<PointLight>());
    collect(registry.view<DirectionalLight>());

    std::ranges::sort(entities, {}, [](const entt::entity entity) { return entt::to_integral(entity); });
    const auto duplicates{std::ranges::unique(entities)};
    entities.erase(duplicates.begin(), duplicates.end());
    return entities;
}

bool IsRoot(const entt::registry& registry, const entt::entity entity) {
    const auto* const relationship{registry.try_get<Relationship>(entity)};
    return !relationship || relationship->Parent == entt::null || !registry.valid(relationship->Parent);
}

// Leading spaces in row labels leave room for the entity icon.
constexpr const char* IconPadding{"      "};

void DrawRowIcon(const float iconLeft, const float rowTop, const float rowHeight, const Icon icon, const ImVec4& color) {
    const float iconSize{ImGui::GetTextLineHeight() * 0.9f};
    EditorWidgets::DrawIcon(ImGui::GetWindowDrawList(), icon, ImVec2{iconLeft + iconSize * 0.5f, rowTop + rowHeight * 0.5f},
                            iconSize, EditorWidgets::ToU32(color));
}

}

void HierarchyPanel::OnRender(entt::dispatcher& dispatcher, entt::registry& registry) {
    if (!ImGui::Begin("Hierarchy", &IsVisible)) {
        ImGui::End();
        return;
    }

    const auto selected{EditorSelection::GetSelected(registry)};
    if (selected != _lastSelected) {
        _revealSelection(selected, registry);
        _lastSelected = selected;
    }

    // Header: search field and "create" button.
    const float buttonWidth{ImGui::GetFrameHeight()};
    EditorWidgets::SearchField("HierarchySearch", _search, sizeof(_search), "Search entities...",
                               ImGui::GetContentRegionAvail().x - buttonWidth - ImGui::GetStyle().ItemSpacing.x);
    ImGui::SameLine();
    if (EditorWidgets::IconButton("##Create", Icon::Plus, "Create entity")) {
        ImGui::OpenPopup("CreateEntityMenu");
    }
    if (ImGui::BeginPopup("CreateEntityMenu")) {
        _drawCreateMenuItems(registry);
        ImGui::EndPopup();
    }
    ImGui::Separator();

    ImGui::BeginChild("##HierarchyTree", ImVec2{0.f, 0.f});

    const auto entities{CollectDisplayableEntities(registry)};
    if (entities.empty()) {
        EditorWidgets::EmptyState("The scene is empty.\nRight-click or press + to create an entity.");
    } else if (_search[0] != '\0') {
        _drawSearchResults(entities, registry);
    } else {
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2{ImGui::GetStyle().FramePadding.x, 3.f});
        for (const auto entity : entities) {
            if (IsRoot(registry, entity)) {
                _drawEntityNode(entity, registry);
            }
        }
        ImGui::PopStyleVar();
    }
    // Ancestors are expanded only once, so the user can still collapse them afterwards.
    _entitiesToReveal.clear();

    // Click on empty space clears the selection; right-click opens the creation menu.
    if (ImGui::IsWindowHovered() && !ImGui::IsAnyItemHovered() && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
        EditorSelection::Clear(registry);
    }
    if (ImGui::BeginPopupContextWindow("##HierarchyContext", ImGuiPopupFlags_MouseButtonRight | ImGuiPopupFlags_NoOpenOverItems)) {
        _drawCreateMenuItems(registry);
        ImGui::EndPopup();
    }
    ImGui::EndChild();

    if (ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) && !ImGui::GetIO().WantTextInput &&
        ImGui::IsKeyPressed(ImGuiKey_Delete, false)) {
        _entityPendingDeletion = EditorSelection::GetSelected(registry);
    }

    ImGui::End();

    if (_entityPendingDeletion != entt::null) {
        EntityUtils::DestroyHierarchy(registry, dispatcher, _entityPendingDeletion);
        _entityPendingDeletion = entt::null;
    }
}

void HierarchyPanel::_drawCreateMenuItems(entt::registry& registry) {
    ImGui::TextDisabled("Create");
    ImGui::Separator();
    if (ImGui::MenuItem("Empty Entity")) {
        const auto entity{registry.create()};
        registry.emplace<Name>(entity, "Empty Entity");
        registry.emplace<RelativeTransform>(entity);
        registry.emplace<WorldTransform>(entity);
        registry.emplace<TransformDirtyFlag>(entity);
        registry.emplace<Relationship>(entity);
        EditorSelection::Select(registry, entity);
    }
    if (ImGui::MenuItem("Point Light")) {
        const auto entity{registry.create()};
        registry.emplace<Name>(entity, "Point Light");
        auto& light{registry.emplace<PointLight>(entity)};
        light.Diffuse = glm::vec3{1.f};
        light.Specular = glm::vec3{1.f};
        light.Ambient = glm::vec3{0.05f};
        registry.emplace<BoundingBox>(entity, Box{glm::vec3{-0.15f}, glm::vec3{0.15f}});
        registry.emplace<RelativeTransform>(entity);
        registry.emplace<WorldTransform>(entity);
        registry.emplace<Relationship>(entity);
        registry.emplace<TransformDirtyFlag>(entity);
        EditorSelection::Select(registry, entity);
    }
    if (ImGui::MenuItem("Directional Light")) {
        const auto entity{registry.create()};
        registry.emplace<Name>(entity, "Directional Light");
        LightFactory::AddDirectionalLight(registry, entity);
        auto& light{registry.get<DirectionalLight>(entity)};
        light.Diffuse = glm::vec3{0.5f};
        light.Specular = glm::vec3{0.5f};
        EditorSelection::Select(registry, entity);
    }
}

void HierarchyPanel::_drawEntityNode(const entt::entity entity, entt::registry& registry) {
    const auto children{GetDisplayableChildren(registry, entity)};
    const bool isSelected{EditorSelection::IsSelected(registry, entity)};

    ImGuiTreeNodeFlags flags{ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_OpenOnDoubleClick |
                             ImGuiTreeNodeFlags_SpanFullWidth | ImGuiTreeNodeFlags_FramePadding};
    if (children.empty()) {
        flags |= ImGuiTreeNodeFlags_Leaf;
    }
    if (isSelected) {
        flags |= ImGuiTreeNodeFlags_Selected;
    }
    if (_entitiesToReveal.contains(entity)) {
        ImGui::SetNextItemOpen(true);
    }

    const float iconLeft{ImGui::GetCursorScreenPos().x + ImGui::GetTreeNodeToLabelSpacing()};
    const auto label{IconPadding + GetDisplayName(registry, entity)};
    const bool isOpen{ImGui::TreeNodeEx(reinterpret_cast<void*>(static_cast<intptr_t>(entt::to_integral(entity))), flags, "%s", label.c_str())};
    const auto [icon, iconColor]{GetIcon(registry, entity)};
    DrawRowIcon(iconLeft, ImGui::GetItemRectMin().y, ImGui::GetItemRectSize().y, icon, iconColor);

    if (ImGui::IsItemClicked(ImGuiMouseButton_Left) && !ImGui::IsItemToggledOpen()) {
        EditorSelection::Select(registry, entity);
    }
    if (isSelected && _scrollToSelection) {
        ImGui::SetScrollHereY(0.5f);
        _scrollToSelection = false;
    }

    _drawEntityContextMenu(entity);

    if (isOpen) {
        for (const auto child : children) {
            _drawEntityNode(child, registry);
        }
        ImGui::TreePop();
    }
}

void HierarchyPanel::_drawSearchResults(const std::vector<entt::entity>& entities, entt::registry& registry) {
    bool hasResults{false};
    for (const auto entity : entities) {
        const auto name{GetDisplayName(registry, entity)};
        if (!EditorWidgets::ContainsIgnoreCase(name, _search)) {
            continue;
        }
        hasResults = true;

        ImGui::PushID(static_cast<int>(entt::to_integral(entity)));
        const float iconLeft{ImGui::GetCursorScreenPos().x};
        const auto label{IconPadding + name};
        if (ImGui::Selectable(label.c_str(), EditorSelection::IsSelected(registry, entity))) {
            EditorSelection::Select(registry, entity);
        }
        const auto [icon, iconColor]{GetIcon(registry, entity)};
        DrawRowIcon(iconLeft, ImGui::GetItemRectMin().y, ImGui::GetItemRectSize().y, icon, iconColor);
        _drawEntityContextMenu(entity);
        ImGui::PopID();
    }

    if (!hasResults) {
        EditorWidgets::EmptyState("No entity matches the search.");
    }
}

void HierarchyPanel::_drawEntityContextMenu(const entt::entity entity) {
    if (ImGui::BeginPopupContextItem("##EntityContext")) {
        if (ImGui::MenuItem("Delete", "Del")) {
            _entityPendingDeletion = entity;
        }
        ImGui::EndPopup();
    }
}

void HierarchyPanel::_revealSelection(const entt::entity selected, const entt::registry& registry) {
    _entitiesToReveal.clear();
    _scrollToSelection = selected != entt::null;
    if (selected == entt::null || !registry.valid(selected)) {
        return;
    }

    const auto* relationship{registry.try_get<Relationship>(selected)};
    while (relationship && relationship->Parent != entt::null && registry.valid(relationship->Parent)) {
        _entitiesToReveal.insert(relationship->Parent);
        relationship = registry.try_get<Relationship>(relationship->Parent);
    }
}
