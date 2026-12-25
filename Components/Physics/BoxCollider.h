#pragma once

#include "Components/Physics/PhysicsFieldInfos.h"
#include "Core/Reflection/Annotations.h"

#include <glm/vec3.hpp>

/**
 * \brief A box that the particles cannot go into, around the position of its entity and turned as it is. It follows
 *  its entity, pushes what it meets on the way and carries what lies on it.
 */
struct VE_COMPONENT(.Category = VE::Reflection::ComponentCategory::Physics) BoxCollider {
    /**
     * \brief Half its sides along the axes of the entity, in the space of the entity, whose scale applies.
     */
    VE_FIELD_AS(VE::Reflection::WithFormerName(VE::PhysicsFields::ColliderSize, "HalfSize"))
    glm::vec3 HalfExtents{0.5f};
};
