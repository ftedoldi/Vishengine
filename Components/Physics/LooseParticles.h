#pragma once

#include "Components/Physics/PhysicsFieldInfos.h"
#include "Core/Reflection/Annotations.h"

#include <glm/vec3.hpp>

// A block of particles that nothing links, which collide with everything: marbles, sand. Made again when replaced
// (PhysicsFactory, registry.replace()): writing into it does nothing.
struct VE_COMPONENT(.Category = VE::Reflection::ComponentCategory::Physics) LooseParticles {
    // Along the X, Y and Z axes of the entity.
    VE_FIELD(.Label = "Particles along", .Tooltip = "The X, Y and Z axes of its entity", .Min = 1.f, .Max = 200.f)
    glm::uvec3 Counts{6, 6, 6};

    // Of each particle, in meters.
    VE_FIELD(.Tooltip = "Of each particle", .Speed = 0.001f, .Min = 0.001f, .Max = 10.f, .Format = "%.3f m")
    float Radius{0.1f};

    // Of each particle, in kilograms.
    VE_FIELD(.Label = "Mass of each", .Speed = 0.001f, .Min = 0.0001f, .Max = 10000.f, .Format = "%.4f kg")
    float Mass{0.05f};

    // Simulated on the GPU instead of the CPU: see PhysicsSystem. For many particles that the game does not read, as debris.
    VE_FIELD_AS(VE::PhysicsFields::OnGpu)
    bool IsOnGpu{false};
};
