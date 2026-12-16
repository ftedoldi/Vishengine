#pragma once

#include "Components/Physics/PhysicsFieldInfos.h"
#include "Core/Reflection/Annotations.h"

#include <glm/vec3.hpp>

// A box that the particles cannot go into, around the position of its entity and turned as it is. It follows its entity: what it meets
// on the way gets its motion, and what lies on it is carried by it.
struct VE_COMPONENT(.Category = VE::Reflection::ComponentCategory::Physics) BoxCollider {
    // Half its sides along the axes of the entity, in its space: as large as the scale of the entity makes them.
    VE_FIELD_AS(VE::PhysicsFields::ColliderSize)
    glm::vec3 HalfSize{0.5f};
};
