#pragma once

#include "Physics/Particles/ParticleSolverSettings.h"

#include <glm/vec3.hpp>

#include <cstddef>
#include <cstdint>

/// @brief What the shaders of a step need of the grid that the contacts are found in.
struct ContactStepSizes {
    float InverseCellSize{};
    uint32_t SlotMask{};
    float LargestRadius{};
    float InverseRegionSize{};
};

/// @brief The values of a step that the shaders share: the block Step of ParticleStep.glsl (std140), which says what each is.
struct GpuStepUniforms {
    glm::vec3 Gravity{};
    float SubstepSeconds{};
    uint32_t ParticleCount{};
    uint32_t MoveCount{};
    uint32_t PlaneCount{};
    uint32_t SolidCount{};
    float InverseSubstepSquared{};
    float Allowance{};
    float RestingSpeed{};
    float Restitution{};
    float Friction{};
    float LeavingLimit{};
    ContactStepSizes Contacts{};
    float StepSeconds{};
    float StepSlack{};
};

static_assert(sizeof(GpuStepUniforms) == 80 && offsetof(GpuStepUniforms, ParticleCount) == 16 && offsetof(GpuStepUniforms, Contacts) == 56 &&
                  offsetof(GpuStepUniforms, StepSlack) == 76,
              "as the std140 layout of the Step block of ParticleStep.glsl");

/// @brief The values that only depend on the settings and on how long the step is. The counts and the grid are left at 0.
/// @pre deltaSeconds and the substeps are more than 0.
[[nodiscard]] GpuStepUniforms MakeStepUniforms(const ParticleSolverSettings& settings, float deltaSeconds);
