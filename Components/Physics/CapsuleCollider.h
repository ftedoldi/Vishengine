#pragma once

#include "Components/Physics/PhysicsFieldInfos.h"
#include "Core/Reflection/Annotations.h"

// A capsule that the particles cannot go into: a cylinder along the Y axis of its entity, with a half sphere at each end. It
// follows its entity: what it meets on the way gets its motion, and what lies on it is carried by it.
struct VE_COMPONENT(.Category = VE::Reflection::ComponentCategory::Physics) CapsuleCollider {
    // In the space of the entity, as HalfHeight: as large as the scale of the entity makes them.
    VE_FIELD_AS(VE::PhysicsFields::ColliderSize)
    float Radius{0.25f};

    // Half the length of its axis, from the center of a round end to the center of the other: it is that and its radius long on
    // each side of its entity.
    VE_FIELD(.Tooltip = "Half the length of its axis, along the Y of its entity, between the centers of its round ends", .Speed = 0.01f,
             .Min = 0.f, .Max = 1000.f)
    float HalfHeight{0.5f};
};
