#pragma once

#include "IPanel.h"

#include <entt/entt.hpp>

/**
 * \brief Shows the components of the selected entity, which the user can change.
 */
class InspectorPanel final : public IPanel {
public:
    InspectorPanel() = default;

    void OnRender(entt::dispatcher& dispatcher, entt::registry& registry) override;
};
