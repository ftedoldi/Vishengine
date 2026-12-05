#pragma once

#include <glm/vec3.hpp>

#include <cstdint>

// How a ParticleSolver, or a GpuParticleSolver, simulates: what the parts of the solver read.
struct ParticleSolverSettings {
    glm::vec3 Gravity{0.f, -9.81f, 0.f};

    // In how many substeps a step is divided. More: stiffer constraints and a more accurate motion, at the cost of more work; the
    // compliance of the constraints means the same whatever the number.
    uint32_t Substeps{10};

    // How much of the speed of an impact is given back by a contact: 0 does not bounce, 1 bounces back as fast as it came.
    float Restitution{0.f};

    // How hard a contact holds what slides along it, of how hard it pushes: 0 is ice, 0.5 wood on wood, 1 rubber. What stays on a
    // slope stays on the ones whose tangent is less than this.
    float Friction{0.f};
};
