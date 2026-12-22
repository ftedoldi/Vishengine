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

/**
 * \brief The planes and the solids of a solver on the GPU, which has them where they are in the current substep.
 */
class GpuColliders {
public:
    /**
     * \brief Makes it without planes and solids.
     * \param device The GPU device. It outlives the colliders.
     */
    explicit GpuColliders(GpuDevice& device);

#pragma region Colliders

    /**
     * \brief Replaces the planes. They are there at once: the particles that are then behind them are taken out, not
     *  thrown.
     * \param planes The planes, in the space of the solver. The particles stay on the side that the normals point to.
     */
    void SetPlanes(std::span<const Plane> planes);

    /**
     * \brief Sends a plane somewhere. It gets there during the next step, so that the particles it meets get its
     *  motion.
     * \param plane The index of the plane, in the order they were set.
     * \param target Where the plane goes, in the space of the solver. When it turns by a right angle or more it is
     *  there at once.
     */
    void MovePlane(uint32_t plane, const Plane& target);

    /**
     * \brief Replaces the solids. They are there at once: the particles that are then inside are taken out, not
     *  thrown.
     * \param solids The solids, in the space of the solver. The triangles of their meshes outlive this.
     */
    void SetSolids(std::span<const Solid> solids);

    /**
     * \brief Sends a solid somewhere. It gets there during the next step, so that the particles it meets get its
     *  motion.
     * \param solid The index of the solid, in the order they were set.
     * \param target Where the solid goes, in the space of the solver. When its shape is another one it changes at
     *  once.
     */
    void MoveSolid(uint32_t solid, const Solid& target);

    /**
     * \brief Moves all the colliders at once, with the places they are sent to, e.g. when the origin of the solver
     *  changes.
     * \param offset How far they go, in meters.
     */
    void Translate(glm::vec3 offset);

#pragma endregion

#pragma region Steps

    /**
     * \brief Begins a step, from where the colliders are, and sends them to the GPU.
     * \param deltaSeconds The time that passes in the step, in seconds, more than 0.
     */
    void BeginStep(float deltaSeconds);

    /**
     * \brief Puts the colliders that were sent somewhere a part of their way, on the GPU too. It is for a step that
     *  has begun.
     * \param progress The part of the step that is done: 0 at its start, 1 at its end.
     */
    void Advance(float progress);

    /**
     * \brief Ends the step: the colliders are where they were sent, and are still. It works also when no step has
     *  begun.
     */
    void EndStep();

    /**
     * \brief Lets the shaders find the colliders.
     */
    void Bind() const;

#pragma endregion

#pragma region Getters

    /**
     * \brief Tells where the planes are now.
     * \return The planes, in the space of the solver, in the order they were set.
     */
    [[nodiscard]] std::span<const Plane> GetPlanes() const;

    /**
     * \brief Tells where the solids are now.
     * \return The solids, in the space of the solver, in the order they were set.
     */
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
