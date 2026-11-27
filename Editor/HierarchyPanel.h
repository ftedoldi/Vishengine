#pragma once

#include "IPanel.h"

#include <entt/entt.hpp>

#include <unordered_set>
#include <vector>

/**
 * @brief Scene tree (left panel): every named entity, mesh node and light, following the Relationship hierarchy.
 *
 * Click to select, Delete to remove the selection with its children, right-click for the context menus.
 * Selecting an entity elsewhere (e.g. picking in the viewport) expands its ancestors and scrolls to it.
 */
class HierarchyPanel final : public IPanel {
public:
    HierarchyPanel() = default;

    void OnRender(entt::dispatcher& dispatcher, entt::registry& registry) override;

private:
    void _drawCreateMenuItems(entt::registry& registry);

    void _drawEntityNode(entt::entity entity, entt::registry& registry);

    void _drawSearchResults(const std::vector<entt::entity>& entities, entt::registry& registry);

    void _drawEntityContextMenu(entt::entity entity);

    // Called when the selection changed: the ancestors of the new selection are expanded once.
    void _revealSelection(entt::entity selected, const entt::registry& registry);

    // Deletion requested from a context menu or shortcut. It is applied after the panel is drawn, because destroying
    // entities while iterating the views used to draw the tree is not safe.
    entt::entity _entityPendingDeletion{entt::null};

    entt::entity _lastSelected{entt::null};

    std::unordered_set<entt::entity> _entitiesToReveal{};

    bool _scrollToSelection{false};

    char _search[128]{};
};
