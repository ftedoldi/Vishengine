#pragma once

#include "IPanel.h"

#include <entt/entt.hpp>

#include <array>
#include <cstddef>
#include <string>
#include <unordered_set>
#include <vector>

// Scene tree (left panel): every named entity, mesh node and light, following the Relationship hierarchy.
//
// Click to select, Delete to remove the selection with its children, right-click for the context menus.
// Selecting an entity elsewhere (e.g. picking in the viewport) expands its ancestors and scrolls to it.
//
// Scenes can have tens of thousands of entities: the list of rows is only rebuilt when the scene changes (see
// _onSceneChanged) or a row is expanded, and only the rows in view are submitted to ImGui.
class HierarchyPanel final : public IPanel {
public:
    HierarchyPanel() = default;

    ~HierarchyPanel() override;

    HierarchyPanel(const HierarchyPanel&) = delete;

    HierarchyPanel& operator=(const HierarchyPanel&) = delete;

    HierarchyPanel(HierarchyPanel&&) = delete;

    HierarchyPanel& operator=(HierarchyPanel&&) = delete;

    void OnRender(entt::dispatcher& dispatcher, entt::registry& registry) override;

private:
#pragma region Private drawing

    void _drawCreateMenuItems(entt::registry& registry);

    void _drawTree(entt::registry& registry);

    // Draws one row of the tree. Returns whether its ImGui tree node is open (then ImGui::TreePop() must be called).
    bool _drawEntityNode(std::size_t rowIndex, entt::registry& registry);

    void _drawSearchResults(entt::registry& registry);

    void _drawEntityContextMenu(entt::entity entity, entt::registry& registry);

#pragma endregion

#pragma region Scene observation

    // Connected to the components that decide what is shown. The relationships and names of existing entities must be
    // changed with registry.patch() to be noticed.
    void _observe(entt::registry& registry);

    void _stopObserving();

    void _onSceneChanged();

#pragma endregion

#pragma region Private updates

    // Rebuilds what depends on the scene, if it changed.
    void _updateEntities(const entt::registry& registry);

    void _updateRows(const entt::registry& registry);

    void _appendRows(entt::entity entity, std::size_t parentRow, const entt::registry& registry);

    void _updateSearchResults(const entt::registry& registry);

    // Called when the selection changed: the ancestors of the new selection are expanded once.
    void _revealSelection(entt::entity selected, const entt::registry& registry);

#pragma endregion

    entt::entity _lastSelected{entt::null};

    // A visible row of the tree, i.e. one whose ancestors are all expanded.
    struct Row {
        static constexpr std::size_t NoParent{static_cast<std::size_t>(-1)};

        entt::entity Entity{entt::null};
        std::size_t Parent{NoParent};
        // The row after the last descendant.
        std::size_t SubtreeEnd{};
        bool HasChildren{};
    };

    entt::registry* _observedRegistry{};

    bool _isSceneDirty{true};

    bool _areRowsDirty{true};

    // Every displayable entity and, among them, the roots; in a stable order.
    std::vector<entt::entity> _entities{};
    std::vector<entt::entity> _roots{};

    std::vector<Row> _rows{};

    std::unordered_set<entt::entity> _expandedEntities{};

    std::vector<entt::entity> _searchResults{};

    // The text _searchResults refer to.
    std::string _searchedText{};

    bool _scrollToSelection{false};

    std::array<char, 128> _search{};
};
