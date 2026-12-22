#pragma once

#include "DataStructures/Plane.h"
#include "Physics/Colliders/MovingPlanes.h"
#include "Physics/Colliders/MovingSolids.h"
#include "Physics/Colliders/Solid.h"
#include "Physics/Gpu/GpuTriangleTrees.h"
#include "Platform/Gpu/GpuBuffer.h"
#include "Platform/Gpu/GpuDevice.h"

#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include <cstdint>
#include <span>
#include <vector>

/// @brief The planes and the solids of a GpuParticleSolver, on the GPU where they are in the current substep.
class GpuColliders {
public:
    explicit GpuColliders(GpuDevice& device);

#pragma region Colliders

    /// @brief Put there at once.
    void SetPlanes(std::span<const Plane> planes);

    /// @brief Goes to target during the next step, so the particles it meets get its motion.
    void MovePlane(uint32_t plane, const Plane& target);

    /// @brief Put there at once.
    void SetSolids(std::span<const Solid> solids);

    /// @brief Goes to target during the next step, so the particles it meets get its motion.
    void MoveSolid(uint32_t solid, const Solid& target);

    void Translate(glm::vec3 offset);

#pragma endregion

#pragma region Steps

    void BeginStep(float deltaSeconds);

    /// @brief Puts the ones that move a part of their way.
    /// @param progress 0 where they were when the step began, 1 where they are when it ends.
    void Advance(float progress);

    /// @brief The ones that moved are where they had to go, also when there was nothing to simulate.
    void EndStep();

    void Bind() const;

#pragma endregion

#pragma region Getters

    [[nodiscard]] std::span<const Plane> GetPlanes() const;

    [[nodiscard]] std::span<const Solid> GetSolids() const;

#pragma endregion

private:
    // Sends where they are now.
    void _upload();

    // The sizes of a solid as ParticleColliders.glsl reads them: the ones of its kind, and of a mesh its first node.
    [[nodiscard]] glm::vec4 _packSizes(const Solid& solid);

    GpuDevice& _device;

    MovingPlanes _planes{};

    MovingSolids _solids{};

    GpuTriangleTrees _meshTrees;

    // The planes and then the solids.
    GpuBuffer _buffer;

    // Scratch memory kept from call to call.
    std::vector<glm::vec4> _transfer{};
};
