#pragma once

#include "Core/Reflection/Annotations.h"

/** @brief How the editor shows fields that several components of the physics have. */
namespace VE::PhysicsFields {

/** @brief The choice of the solver, the same for every object made of particles. */
inline constexpr Reflection::FieldInfo OnGpu{
    .Label = "On the GPU",
    .Tooltip = "Simulated on the GPU, for many particles that the game does not read, as debris or a heap of sand. It then touches the "
               "colliders, but not the objects on the CPU",
};

/** @brief A size of a collider, which is in the space of its entity. */
inline constexpr Reflection::FieldInfo ColliderSize{
    .Tooltip = "In the space of its entity: as large as its scale makes it",
    .Speed = 0.01f,
    .Min = 0.001f,
    .Max = 1000.f,
};

}
