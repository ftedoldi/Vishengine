#pragma once

#include <entt/entt.hpp>

// Base interface for all editor panels.
//
// Every panel must implement OnRender() which is called once per frame
// inside the ImGui render loop.
class IPanel {
public:
    virtual ~IPanel() = default;

    // Called every frame to draw the panel.
    virtual void OnRender(entt::dispatcher& dispatcher, entt::registry& registry) = 0;

    // Whether the panel is currently visible.
    bool IsVisible{true};
};
