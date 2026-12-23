#pragma once

#include "Core/Reflection/Annotations.h"

/**
 * \brief How the editor shows the fields that several components of the physics have.
 */
namespace VE::PhysicsFields {

/**
 * \brief A size of a collider, which is in the space of its entity.
 */
inline constexpr Reflection::FieldInfo ColliderSize{
    .Tooltip = "In the space of its entity: as large as its scale makes it",
    .Speed = 0.01f,
    .Min = 0.001f,
    .Max = 1000.f,
};

}
