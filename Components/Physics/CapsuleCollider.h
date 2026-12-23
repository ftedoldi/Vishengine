#pragma once

#include "Components/Physics/PhysicsFieldInfos.h"
#include "Core/Reflection/Annotations.h"

/**
 * \brief A capsule that the particles cannot go into: a cylinder along the Y of its entity, with a half sphere at each
 *  end. It follows its entity, pushes what it meets and carries what lies on it.
 */
struct VE_COMPONENT(.Category = VE::Reflection::ComponentCategory::Physics) CapsuleCollider {
    /**
     * \brief The radius of the cylinder and of its ends, in the space of the entity, whose scale applies.
     */
    VE_FIELD_AS(VE::PhysicsFields::ColliderSize)
    float Radius{0.25f};

    /**
     * \brief Half the length of the cylinder, without the round ends, in the space of the entity, whose scale applies.
     */
    VE_FIELD(.Tooltip = "Half the length of its axis, along the Y of its entity, between the centers of its round ends", .Speed = 0.01f,
             .Min = 0.f, .Max = 1000.f)
    float HalfHeight{0.5f};
};
