#pragma once

#include "IPanel.h"

#include <entt/entt.hpp>
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

/**
 * \brief Shows the components of the selected entity, which the user can change.
 */
class InspectorPanel final : public IPanel {
public:
    InspectorPanel() = default;

    void OnRender(entt::dispatcher& dispatcher, entt::registry& registry) override;

private:
    void _drawTransformComponent(entt::entity entity, entt::registry& registry);

    // Euler angles shown for the selected rotation. Converting quaternion -> Euler every frame makes the values jump
    // while dragging (several Euler triplets describe the same rotation), so the edited angles are kept as long as
    // the rotation is the one they produced.
    entt::entity _eulerEntity{entt::null};
    glm::quat _eulerRotation{};
    glm::vec3 _eulerDegrees{};
};
