#include "PhysicsFactory.h"

#include "Components/BoundingBox.h"
#include "TransformUtils.h"

namespace PhysicsFactory {

void AddRope(entt::registry& registry, const entt::entity entity, const Rope& rope) {
    registry.emplace_or_replace<Rope>(entity, rope);
    static_cast<void>(registry.get_or_emplace<BoundingBox>(entity, Box{glm::vec3{-0.1f}, glm::vec3{0.1f}}));
    TransformUtils::AddTransform(registry, entity);
}

}
