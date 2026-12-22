#pragma once

#include <glm/vec3.hpp>

#include <cstdint>

/**
 * \brief How the particles are simulated, on the CPU and on the GPU.
 */
struct ParticleSolverSettings {
    /**
     * \brief How the gravity accelerates the particles, in meters per second squared.
     */
    glm::vec3 Gravity{0.f, -9.81f, 0.f};

    /**
     * \brief In how many substeps a step is divided. More of them make the constraints stiffer and the motion more
     *  accurate, and cost more.
     */
    uint32_t Substeps{10};

    /**
     * \brief How much of the speed of an impact is given back: with 0 it does not bounce, with 1 it bounces back as
     *  fast as it came.
     */
    float Restitution{0.f};

    /**
     * \brief How hard a contact holds what slides along it, of how hard it pushes: 0 is ice, 0.5 wood on wood, 1
     *  rubber. What lies on a slope stays there if its tangent is less than this.
     */
    float Friction{0.f};
};
