#pragma once

#include <glm/vec3.hpp>

#include <cstdint>

// How the physics simulates, read by PhysicsSystem at every frame.
struct PhysicsSettings {
    glm::vec3 Gravity{0.f, -9.81f, 0.f};

    // See ParticleSolverSettings.
    uint32_t Substeps{10};

    // Where the origin of the solver is in the world: the physics is precise within a few hundred meters of it (see ParticleSolver).
    glm::vec3 Origin{0.f};

    // See ParticleSolverSettings.
    float Restitution{0.f};

    // See ParticleSolverSettings.
    float Friction{0.5f};

    // A line along each constraint, a cross on each particle that collides, a grid on each plane, the shape of each solid. In
    // DebugLines, but for the ones of the particles that are on the GPU, which are drawn from there: see ParticleLines.
    bool DrawDebugLines{false};
};
