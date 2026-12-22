#pragma once

#include "IPanel.h"

#include <entt/entt.hpp>

#include <array>
#include <cstddef>
#include <string>
#include <unordered_set>
#include <vector>

/**
 * \brief Shows the tree of the scene: every entity with a name, mesh node and light, but the cameras. Entities are
 *  selected, made and deleted, with their children, here. What is selected elsewhere is brought into view.
 */
class HierarchyPanel final : public IPanel {
public:
    HierarchyPanel();

    ~HierarchyPanel() override;

    HierarchyPanel(const HierarchyPanel&) = delete;

    HierarchyPanel& operator=(const HierarchyPanel&) = delete;

    HierarchyPanel(HierarchyPanel&&) = delete;

    HierarchyPanel& operator=(HierarchyPanel&&) = delete;

    void OnRender(entt::dispatcher& dispatcher, entt::registry& registry) override;

private:
#pragma region Private drawing

    void _drawTree(entt::registry& registry);

    // Draws one row of the tree. Returns whether its ImGui tree node is open (then ImGui::TreePop() must be called).
    bool _drawEntityNode(std::size_t rowIndex, entt::registry& registry);

    void _drawSearchResults(entt::registry& registry);

#pragma endregion

#pragma region Scene observation

    // Connected to the components that decide what is shown. The relationships and names of existing entities must be
    // changed with registry.patch() to be noticed.
    void _observe(entt::registry& registry);

    void _stopObserving();

    void _onSceneChanged();

#pragma endregion

#pragma region Private updates

    // Rebuilds what depends on the scene, if it changed. A scene can have tens of thousands of entities: the rows are made again
    // only when it changes or a row is expanded, and only the ones in view are given to ImGui.
    void _updateEntities(const entt::registry& registry);

    void _updateRows(const entt::registry& registry);

    void _appendRows(entt::entity entity, std::size_t parentRow, const entt::registry& registry);

    void _updateSearchResults(const entt::registry& registry);

    // Called when the selection changed: the ancestors of the new selection are expanded once.
    void _revealSelection(entt::entity selected, const entt::registry& registry);

#pragma endregion

    entt::entity _lastSelected{entt::null};

    // Defined in the .cpp, the only one that reads it. The vector of them has no {}: GCC would need it complete here.
    struct Row;

    entt::registry* _observedRegistry{};

    bool _isSceneDirty{true};

    bool _areRowsDirty{true};

    // Every displayable entity and, among them, the roots; in a stable order.
    std::vector<entt::entity> _entities{};
    std::vector<entt::entity> _roots{};

    std::vector<Row> _rows;

    std::unordered_set<entt::entity> _expandedEntities{};

    std::vector<entt::entity> _searchResults{};

    // The text _searchResults refer to.
    std::string _searchedText{};

    bool _scrollToSelection{false};

    std::array<char, 128> _search{};
};
