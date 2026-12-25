#pragma once

#include "Physics/Particles/ParticleSolverSettings.h"

#include <glm/vec3.hpp>

#include <cstddef>
#include <cstdint>

/**
 * \brief What the shaders of a step need to know to find the contacts between the particles. The sizes are in meters.
 */
struct ContactStepSizes {
    /**
     * \brief 1 / the size of a cell of the grid in which the contacts are found.
     */
    float InverseCellSize{};

    /**
     * \brief How many slots the grid has, less one. They are a power of two.
     */
    uint32_t SlotMask{};

    /**
     * \brief The radius of the largest particle.
     */
    float LargestRadius{};

    /**
     * \brief 1 / the size of the regions that tell which particles have something to touch in the step.
     */
    float InverseRegionSize{};
};

/**
 * \brief The values of a step that the shaders share, laid out as they read them. The gravity, the restitution and the
 *  friction are the ones of the settings.
 */
struct GpuStepUniforms {
    glm::vec3 Gravity{};
    float SubstepSeconds{};
    uint32_t ParticleCount{};

    /**
     * \brief How many fixed particles go somewhere during the step.
     */
    uint32_t MoveCount{};

    uint32_t PlaneCount{};
    uint32_t SolidCount{};

    /**
     * \brief 1 / the square of the substep.
     */
    float InverseSubstepSquared{};

    /**
     * \brief The most that the depenetration from a collider may add to the motion of a particle in a substep, in meters.
     */
    float MaxDepenetrationMotion{};

    /**
     * \brief The speed under which an impact does not bounce, in meters per second.
     */
    float RestitutionThreshold{};

    float Restitution{};
    float Friction{};

    /**
     * \brief The most that the depenetration from other particles may add to the motion of a particle in a substep, in
     *  meters.
     */
    float MaxPairDepenetrationMotion{};

    ContactStepSizes Contacts{};
    float StepSeconds{};

    /**
     * \brief How much the gravity may add to the way of a particle during the step, in meters.
     */
    float StepSlack{};
};

static_assert(sizeof(GpuStepUniforms) == 80 && offsetof(GpuStepUniforms, ParticleCount) == 16 && offsetof(GpuStepUniforms, Contacts) == 56 &&
                  offsetof(GpuStepUniforms, StepSlack) == 76,
              "as the std140 layout of the Step block of ParticleStep.glsl");

/**
 * \brief Makes the values that depend only on the settings and on how long the step is.
 * \param settings How the particles are simulated, in at least one substep.
 * \param deltaSeconds The time that passes in the step, in seconds, more than 0.
 * \return The values. The counts and the sizes of the contacts are left at 0.
 */
[[nodiscard]] GpuStepUniforms MakeStepUniforms(const ParticleSolverSettings& settings, float deltaSeconds);
