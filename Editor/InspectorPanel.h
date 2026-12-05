#pragma once

#include "IPanel.h"

#include <entt/entt.hpp>
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

// Shows and edits the components of the selected entity (right panel).
class InspectorPanel final : public IPanel {
public:
    InspectorPanel() = default;

    void OnRender(entt::dispatcher& dispatcher, entt::registry& registry) override;

private:
    void _drawHeader(entt::entity entity, entt::registry& registry);

    void _drawTransformComponent(entt::entity entity, entt::registry& registry);

    void _drawMeshComponent(entt::entity entity, entt::registry& registry) const;

    void _drawPointLightComponent(entt::entity entity, entt::registry& registry) const;

    void _drawDirectionalLightComponent(entt::entity entity, entt::registry& registry) const;

    void _drawCameraComponent(entt::entity entity, entt::registry& registry) const;

    // The objects made of particles. A change gives the object another description (PhysicsFactory): the physics makes it again
    // from it, at rest where its entity is.
    void _drawRopeComponent(entt::entity entity, entt::registry& registry) const;

    void _drawClothComponent(entt::entity entity, entt::registry& registry) const;

    void _drawLooseParticlesComponent(entt::entity entity, entt::registry& registry) const;

    // The planes, the spheres and the boxes that stop the particles: read by the physics at every frame.
    void _drawColliderComponents(entt::entity entity, entt::registry& registry) const;

    void _drawAddComponentButton(entt::entity entity, entt::registry& registry) const;

    // Euler angles shown for the selected rotation. Converting quaternion -> Euler every frame makes the values jump
    // while dragging (several Euler triplets describe the same rotation), so the edited angles are kept as long as
    // the rotation is the one they produced.
    entt::entity _eulerEntity{entt::null};
    glm::quat _eulerRotation{};
    glm::vec3 _eulerDegrees{};
};
