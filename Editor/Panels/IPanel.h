#pragma once

#include <entt/entt.hpp>

/**
 * \brief A panel of the editor.
 */
class IPanel {
public:
    virtual ~IPanel() = default;

    /**
     * \brief Lays out the panel, inside a frame of ImGui. Called in every frame in which the panel is visible.
     * \param dispatcher Gets the events of what the user asks.
     * \param registry The registry of the scene.
     */
    virtual void OnRender(entt::dispatcher& dispatcher, entt::registry& registry) = 0;

    /**
     * \brief Whether the panel is shown. The user can change it.
     */
    bool IsVisible{true};
};
