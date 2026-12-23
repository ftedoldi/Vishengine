#pragma once

#include "Components/Physics/PhysicsFieldInfos.h"
#include "Core/Reflection/Annotations.h"

/**
 * \brief A sphere that the particles cannot go into, around the position of its entity. It follows its entity, pushes
 *  what it meets on the way and carries what lies on it.
 */
struct VE_COMPONENT(.Category = VE::Reflection::ComponentCategory::Physics) SphereCollider {
    /**
     * \brief The radius of the sphere, in the space of the entity, whose scale applies.
     */
    VE_FIELD_AS(VE::PhysicsFields::ColliderSize)
    float Radius{0.5f};
};
