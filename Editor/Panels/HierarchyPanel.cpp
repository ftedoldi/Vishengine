#include "HierarchyPanel.h"

#include "Camera/CameraFactory.h"
#include "Components/Camera/ActiveCameraTag.h"
#include "Components/Camera/Camera.h"
#include "Components/DeadTag.h"
#include "Components/Lights/DirectionalLight.h"
#include "Components/Lights/PointLight.h"
#include "Components/MeshNode.h"
#include "Components/Name.h"
#include "Components/NotSavedTag.h"
#include "Components/Relationship.h"
#include "Components/Transforms/WorldTransform.h"
#include "Coordinates/Transform.h"
#include "Core/Factories/LightFactory.h"
#include "Core/Factories/PhysicsFactory.h"
#include "Core/TransformUtils.h"
#include "Editor/EditorSelection.h"
#include "Editor/EntityNames.h"
#include "Editor/UI/EditorDragDrop.h"
#include "Editor/UI/EditorTheme.h"
#include "Editor/UI/EditorWidgets.h"

#include "imgui.h"

#include <algorithm>
#include <iterator>
#include <ranges>
#include <string>

namespace {

using EditorWidgets::Icon;

// Entities shown in the tree. The camera of the editor is not of the scene, and the mesh entities belong to their node.
bool IsDisplayable(const entt::registry& registry, const entt::entity entity) {
    if (!registry.valid(entity) || registry.all_of<NotSavedTag>(entity)) {
        return false;
    }
    return registry.any_of<Name, MeshNode, PointLight, DirectionalLight, Camera>(entity);
}

std::pair<Icon, ImVec4> GetIcon(const entt::registry& registry, const entt::entity entity) {
    if (registry.all_of<DirectionalLight>(entity)) {
        return {Icon::DirectionalLight, EditorTheme::Colors::Light};
    }
    if (registry.all_of<PointLight>(entity)) {
        return {Icon::PointLight, EditorTheme::Colors::Light};
    }
    if (registry.all_of<Camera>(entity)) {
        return {Icon::Camera, EditorTheme::Colors::Camera};
    }
    if (registry.all_of<MeshNode>(entity)) {
        return {Icon::Mesh, EditorTheme::Colors::Mesh};
    }
    return {Icon::Entity, EditorTheme::Colors::TextMuted};
}

bool HasDisplayableChildren(const entt::registry& registry, const entt::entity entity) {
    const auto* const relationship{registry.try_get<Relationship>(entity)};
    return relationship && std::ranges::any_of(relationship->Children, [&registry](const entt::entity child) { return IsDisplayable(registry, child); });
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
    collect(registry.view<Camera>());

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

void DrawRowIcon(const float iconLeft, const float rowTop, const float rowHeight, const Icon icon, const ImVec4 color) {
    const float iconSize{ImGui::GetTextLineHeight() * 0.9f};
    EditorWidgets::DrawIcon(ImGui::GetWindowDrawList(), icon, ImVec2{iconLeft + iconSize * 0.5f, rowTop + rowHeight * 0.5f},
                            iconSize, EditorWidgets::ToU32(color));
}

template<typename... Components>
void ConnectAll(entt::registry& registry, HierarchyPanel* const panel, auto connect) {
    (connect(registry.template on_construct<Components>(), panel), ...);
    (connect(registry.template on_update<Components>(), panel), ...);
    (connect(registry.template on_destroy<Components>(), panel), ...);
}

// Where the scene is seen from now, and as it is seen: what is on the screen is what the new camera shows.
void CreateCamera(entt::registry& registry) {
    const auto entity{registry.create()};
    registry.emplace<Name>(entity, "Camera");
    const auto activeCameras{registry.view<const ActiveCameraTag, const Camera, const WorldTransform>()};
    if (activeCameras.begin() != activeCameras.end()) {
        const auto [camera, worldTransform]{activeCameras.get(*activeCameras.begin())};
        TransformUtils::AddTransform(registry, entity, worldTransform.Value);
        // A copy: adding a camera may move the others.
        CameraFactory::AddCamera(registry, entity, Camera{camera});
    } else {
        CameraFactory::AddCamera(registry, entity);
    }
    EditorSelection::Select(registry, entity);
}

void DrawCreateMenuItems(entt::registry& registry) {
    ImGui::TextDisabled("Create");
    ImGui::Separator();
    if (ImGui::MenuItem("Empty Entity")) {
        const auto entity{registry.create()};
        registry.emplace<Name>(entity, "Empty Entity");
        TransformUtils::AddTransform(registry, entity);
        EditorSelection::Select(registry, entity);
    }
    if (ImGui::MenuItem("Point Light")) {
        const auto entity{registry.create()};
        registry.emplace<Name>(entity, "Point Light");
        LightFactory::AddPointLight(registry, entity);
        EditorSelection::Select(registry, entity);
    }
    if (ImGui::MenuItem("Spot Light")) {
        const auto entity{registry.create()};
        registry.emplace<Name>(entity, "Spot Light");
        LightFactory::AddSpotLight(registry, entity);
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
    if (ImGui::MenuItem("Camera")) {
        CreateCamera(registry);
    }
    ImGui::Separator();
    // The physics objects go where the camera sees them: offset is in the space of the camera, which looks towards -Z.
    const auto inFrontOfTheCamera{[&registry](const glm::vec3 offset) {
        const auto cameras{registry.view<const ActiveCameraTag, const WorldTransform>()};
        return cameras.begin() == cameras.end() ? offset : cameras.get<const WorldTransform>(*cameras.begin()).Value.TransformPosition(offset);
    }};
    const auto makeObject{[&registry](const char* const name, const glm::vec3 position) {
        const auto entity{registry.create()};
        registry.emplace<Name>(entity, name);
        TransformUtils::AddTransform(registry, entity, Transform{position});
        EditorSelection::Select(registry, entity);
        return entity;
    }};
    if (ImGui::MenuItem("Rope")) {
        // It hangs along the X axis, and falls when the simulation runs.
        PhysicsFactory::AddRope(registry, makeObject("Rope", inFrontOfTheCamera({-1.f, 1.f, -6.f})));
    }
    if (ImGui::MenuItem("Cloth")) {
        // Flat, held by the two corners of its edge along the X axis: it swings down when the simulation runs.
        PhysicsFactory::AddCloth(registry, makeObject("Cloth", inFrontOfTheCamera({0.f, 1.5f, -7.f})));
    }
    if (ImGui::MenuItem("Loose Particles")) {
        PhysicsFactory::AddLooseParticles(registry, makeObject("Loose Particles", inFrontOfTheCamera({0.f, 1.f, -6.f})));
    }
    if (ImGui::MenuItem("Physics Floor")) {
        // Below the camera, as far as the floor of the default scene is below where the camera starts.
        PhysicsFactory::AddPlaneCollider(registry, makeObject("Physics Floor", inFrontOfTheCamera({0.f, -1.5f, 0.f})));
    }
    // Under where the rope, the cloth and the loose particles are made: they fall on them.
    if (ImGui::MenuItem("Physics Sphere")) {
        PhysicsFactory::AddSphereCollider(registry, makeObject("Physics Sphere", inFrontOfTheCamera({0.f, -0.5f, -6.f})));
    }
    if (ImGui::MenuItem("Physics Box")) {
        PhysicsFactory::AddBoxCollider(registry, makeObject("Physics Box", inFrontOfTheCamera({0.f, -0.5f, -6.f})));
    }
    if (ImGui::MenuItem("Physics Capsule")) {
        PhysicsFactory::AddCapsuleCollider(registry, makeObject("Physics Capsule", inFrontOfTheCamera({0.f, -0.5f, -6.f})));
    }
}

void DrawEntityContextMenu(const entt::entity entity, entt::registry& registry) {
    if (ImGui::BeginPopupContextItem("##EntityContext")) {
        if (ImGui::MenuItem("Delete", "Del")) {
            registry.emplace_or_replace<DeadTag>(entity);
        }
        ImGui::EndPopup();
    }
}

}

// A visible row of the tree, i.e. one whose ancestors are all expanded.
struct HierarchyPanel::Row {
    static constexpr std::size_t NoParent{static_cast<std::size_t>(-1)};

    entt::entity Entity{entt::null};
    std::size_t Parent{NoParent};
    // The row after the last descendant.
    std::size_t SubtreeEnd{};
    bool HasChildren{};
};

// Here, where Row is known: the members are made, and destroyed if one throws.
HierarchyPanel::HierarchyPanel() = default;

HierarchyPanel::~HierarchyPanel() {
    _stopObserving();
}

void HierarchyPanel::OnRender(entt::dispatcher&, entt::registry& registry) {
    if (!ImGui::Begin("Hierarchy", &IsVisible)) {
        ImGui::End();
        return;
    }

    const auto selected{EditorSelection::GetSelected(registry)};
    _observe(registry);
    _updateEntities(registry);
    if (selected != _lastSelected) {
        _revealSelection(selected, registry);
        _lastSelected = selected;
    }

    // Header: search field and "create" button.
    const float buttonWidth{ImGui::GetFrameHeight()};
    EditorWidgets::SearchField("HierarchySearch", _search, "Search entities...",
                               ImGui::GetContentRegionAvail().x - buttonWidth - ImGui::GetStyle().ItemSpacing.x);
    ImGui::SameLine();
    if (EditorWidgets::IconButton("##Create", Icon::Plus, "Create entity")) {
        ImGui::OpenPopup("CreateEntityMenu");
    }
    if (ImGui::BeginPopup("CreateEntityMenu")) {
        DrawCreateMenuItems(registry);
        ImGui::EndPopup();
    }
    ImGui::Separator();

    ImGui::BeginChild("##HierarchyTree", ImVec2{0.f, 0.f});

    if (_entities.empty()) {
        EditorWidgets::EmptyState("The scene is empty.\nRight-click or press + to create an entity.");
    } else if (_search[0] != '\0') {
        _drawSearchResults(registry);
    } else {
        _drawTree(registry);
    }

    // Click on empty space clears the selection; right-click opens the creation menu.
    if (ImGui::IsWindowHovered() && !ImGui::IsAnyItemHovered() && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
        EditorSelection::Clear(registry);
    }
    if (ImGui::BeginPopupContextWindow("##HierarchyContext", ImGuiPopupFlags_MouseButtonRight | ImGuiPopupFlags_NoOpenOverItems)) {
        DrawCreateMenuItems(registry);
        ImGui::EndPopup();
    }
    ImGui::EndChild();

    if (ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) && !ImGui::GetIO().WantTextInput &&
        ImGui::IsKeyPressed(ImGuiKey_Delete, false)) {
        if (const auto selectedEntity{EditorSelection::GetSelected(registry)}; selectedEntity != entt::null) {
            registry.emplace_or_replace<DeadTag>(selectedEntity);
        }
    }

    ImGui::End();
}

#pragma region Private drawing

void HierarchyPanel::_drawTree(entt::registry& registry) {
    _updateRows(registry);

    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2{ImGui::GetStyle().FramePadding.x, 3.f});
    const float rowHeight{ImGui::GetFrameHeightWithSpacing()};
    const float top{ImGui::GetCursorPosY()};
    const auto rowY{[top, rowHeight](const std::size_t row) { return top + static_cast<float>(row) * rowHeight; }};

    if (_scrollToSelection) {
        const auto row{std::ranges::find(_rows, _lastSelected, &Row::Entity)};
        if (row != _rows.end()) {
            const auto index{static_cast<std::size_t>(row - _rows.begin())};
            ImGui::SetScrollY(rowY(index) - (ImGui::GetWindowHeight() - rowHeight) * 0.5f);
        }
        _scrollToSelection = false;
    }

    // The rows in view, plus some more so that the keyboard navigation can move to them.
    constexpr std::size_t extraRows{2};
    const float scroll{std::max(ImGui::GetScrollY() - top, 0.f)};
    auto firstRow{static_cast<std::size_t>(scroll / rowHeight)};
    const auto lastRow{std::min(firstRow + static_cast<std::size_t>(ImGui::GetWindowHeight() / rowHeight) + 1 + extraRows, _rows.size())};
    firstRow -= std::min(firstRow, extraRows);

    // The ancestors of the first row come first: they define the indentation and the IDs of the rows below them.
    std::vector<std::size_t> openRows{};
    if (firstRow < _rows.size()) {
        std::vector<std::size_t> ancestors{};
        for (auto row{_rows[firstRow].Parent}; row != Row::NoParent; row = _rows[row].Parent) {
            ancestors.push_back(row);
        }
        for (const auto row : std::views::reverse(ancestors)) {
            ImGui::SetCursorPosY(rowY(row));
            if (!_drawEntityNode(row, registry)) {
                // Collapsed in this very frame: continue after it.
                firstRow = _rows[row].SubtreeEnd;
                break;
            }
            openRows.push_back(row);
        }
    }

    for (auto row{firstRow}; row < lastRow;) {
        while (!openRows.empty() && row >= _rows[openRows.back()].SubtreeEnd) {
            ImGui::TreePop();
            openRows.pop_back();
        }
        ImGui::SetCursorPosY(rowY(row));
        const bool isOpen{_drawEntityNode(row, registry)};
        if (isOpen) {
            openRows.push_back(row);
        }
        row = isOpen ? row + 1 : _rows[row].SubtreeEnd;
    }
    for (std::size_t i{0}; i < openRows.size(); ++i) {
        ImGui::TreePop();
    }

    // The total height, for the scroll bar.
    ImGui::SetCursorPosY(rowY(_rows.size()) - ImGui::GetStyle().ItemSpacing.y);
    ImGui::Dummy(ImVec2{0.f, 0.f});
    ImGui::PopStyleVar();
}

bool HierarchyPanel::_drawEntityNode(const std::size_t rowIndex, entt::registry& registry) {
    const auto& row{_rows[rowIndex]};
    const auto entity{row.Entity};
    const bool isSelected{EditorSelection::IsSelected(registry, entity)};
    const bool wasExpanded{_expandedEntities.contains(entity)};

    ImGuiTreeNodeFlags flags{ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_OpenOnDoubleClick |
                             ImGuiTreeNodeFlags_SpanFullWidth | ImGuiTreeNodeFlags_FramePadding};
    if (!row.HasChildren) {
        flags |= ImGuiTreeNodeFlags_Leaf;
    }
    if (isSelected) {
        flags |= ImGuiTreeNodeFlags_Selected;
    }
    ImGui::SetNextItemOpen(wasExpanded);

    const float iconLeft{ImGui::GetCursorScreenPos().x + ImGui::GetTreeNodeToLabelSpacing()};
    const auto name{EntityNames::GetDisplayName(registry, entity)};
    const auto label{IconPadding + name};
    const bool isOpen{ImGui::TreeNodeEx(reinterpret_cast<void*>(static_cast<intptr_t>(entt::to_integral(entity))), flags, "%s", label.c_str())};
    const auto [icon, iconColor]{GetIcon(registry, entity)};
    DrawRowIcon(iconLeft, ImGui::GetItemRectMin().y, ImGui::GetItemRectSize().y, icon, iconColor);

    // When the button is released: one that is dragged into a field of the inspector must not take the place of what is in there.
    if (ImGui::IsItemDeactivated() && ImGui::IsItemHovered() && !ImGui::IsItemToggledOpen()) {
        EditorSelection::Select(registry, entity);
    }
    EditorDragDrop::EntitySource(entity, name.c_str());
    DrawEntityContextMenu(entity, registry);

    // Leaves are always open for ImGui.
    if (row.HasChildren && isOpen != wasExpanded) {
        if (isOpen) {
            _expandedEntities.insert(entity);
        } else {
            _expandedEntities.erase(entity);
        }
        _areRowsDirty = true;
    }
    return isOpen;
}

void HierarchyPanel::_drawSearchResults(entt::registry& registry) {
    _updateSearchResults(registry);
    if (_searchResults.empty()) {
        EditorWidgets::EmptyState("No entity matches the search.");
        return;
    }

    ImGuiListClipper clipper{};
    clipper.Begin(static_cast<int>(_searchResults.size()));
    while (clipper.Step()) {
        for (int i{clipper.DisplayStart}; i < clipper.DisplayEnd; ++i) {
            const auto entity{_searchResults[static_cast<std::size_t>(i)]};
            ImGui::PushID(static_cast<int>(entt::to_integral(entity)));
            const float iconLeft{ImGui::GetCursorScreenPos().x};
            const auto label{IconPadding + EntityNames::GetDisplayName(registry, entity)};
            if (ImGui::Selectable(label.c_str(), EditorSelection::IsSelected(registry, entity))) {
                EditorSelection::Select(registry, entity);
            }
            const auto [icon, iconColor]{GetIcon(registry, entity)};
            DrawRowIcon(iconLeft, ImGui::GetItemRectMin().y, ImGui::GetItemRectSize().y, icon, iconColor);
            DrawEntityContextMenu(entity, registry);
            ImGui::PopID();
        }
    }
}

#pragma endregion

#pragma region Scene observation

void HierarchyPanel::_observe(entt::registry& registry) {
    if (_observedRegistry == &registry) {
        return;
    }
    _stopObserving();
    _observedRegistry = &registry;
    _isSceneDirty = true;
    ConnectAll<Name, MeshNode, PointLight, DirectionalLight, Camera, NotSavedTag, Relationship>(registry, this, [](auto sink, HierarchyPanel* const panel) {
        sink.template connect<&HierarchyPanel::_onSceneChanged>(panel);
    });
}

void HierarchyPanel::_stopObserving() {
    if (_observedRegistry) {
        ConnectAll<Name, MeshNode, PointLight, DirectionalLight, Camera, NotSavedTag, Relationship>(*_observedRegistry, this, [](auto sink, HierarchyPanel* const panel) {
            sink.disconnect(panel);
        });
        _observedRegistry = nullptr;
    }
}

void HierarchyPanel::_onSceneChanged() {
    _isSceneDirty = true;
}

#pragma endregion

#pragma region Private updates

void HierarchyPanel::_updateEntities(const entt::registry& registry) {
    if (!_isSceneDirty) {
        return;
    }
    _isSceneDirty = false;
    _areRowsDirty = true;
    _searchedText.clear();

    _entities = CollectDisplayableEntities(registry);
    _roots.clear();
    std::ranges::copy_if(_entities, std::back_inserter(_roots), [&registry](const entt::entity entity) { return IsRoot(registry, entity); });
    std::erase_if(_expandedEntities, [&registry](const entt::entity entity) { return !registry.valid(entity); });
}

void HierarchyPanel::_updateRows(const entt::registry& registry) {
    if (!_areRowsDirty) {
        return;
    }
    _areRowsDirty = false;
    _rows.clear();
    for (const auto root : _roots) {
        _appendRows(root, Row::NoParent, registry);
    }
}

void HierarchyPanel::_appendRows(const entt::entity entity, const std::size_t parentRow, const entt::registry& registry) {
    const auto rowIndex{_rows.size()};
    const bool hasChildren{HasDisplayableChildren(registry, entity)};
    _rows.push_back(Row{entity, parentRow, 0, hasChildren});
    if (hasChildren && _expandedEntities.contains(entity)) {
        for (const auto child : registry.get<Relationship>(entity).Children) {
            if (IsDisplayable(registry, child)) {
                _appendRows(child, rowIndex, registry);
            }
        }
    }
    _rows[rowIndex].SubtreeEnd = _rows.size();
}

void HierarchyPanel::_updateSearchResults(const entt::registry& registry) {
    if (_searchedText == _search.data()) {
        return;
    }
    _searchedText = _search.data();
    _searchResults.clear();
    std::ranges::copy_if(_entities, std::back_inserter(_searchResults), [this, &registry](const entt::entity entity) {
        return EditorWidgets::ContainsIgnoreCase(EntityNames::GetDisplayName(registry, entity), _search.data());
    });
}

void HierarchyPanel::_revealSelection(const entt::entity selected, const entt::registry& registry) {
    _scrollToSelection = selected != entt::null;
    if (selected == entt::null || !registry.valid(selected)) {
        return;
    }

    // Expanded only once, so the user can still collapse them afterwards.
    const auto* relationship{registry.try_get<Relationship>(selected)};
    while (relationship && relationship->Parent != entt::null && registry.valid(relationship->Parent)) {
        if (_expandedEntities.insert(relationship->Parent).second) {
            _areRowsDirty = true;
        }
        relationship = registry.try_get<Relationship>(relationship->Parent);
    }
}

#pragma endregion
