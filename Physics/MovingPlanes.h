#pragma once

#include "DataStructures/Plane.h"

#include <glm/vec3.hpp>

#include <cstdint>
#include <span>
#include <vector>

// The planes that the colliding particles of a solver stay above, on the side their normals point to:
// dot(Normal, position) + Distance >= radius. A plane that is moved goes to its new place during the next step, a part in each substep:
// the particles it meets get its motion, as from a floor that rises under them.
// It only knows where the planes are, for the solver on the CPU and for the one on the GPU: it pushes nothing.
class MovingPlanes {
public:
    // How fast the surface of a plane goes along its normal during the current step, where a position is:
    // dot(Gradient, position) + Offset. It depends on the position when the plane turns.
    struct Speed {
        glm::vec3 Gradient{};
        float Offset{};
    };

#pragma region Placement

    // Puts them there at once: the particles that are then under a plane are taken out of it, not thrown.
    void Set(std::span<const Plane> planes);

    // Moves a plane (its index in the ones set) to target during the next step. Turned by more than a right angle, it is put there at
    // once.
    void Move(uint32_t plane, const Plane& target);

    // Moves them all by offset, e.g. when the origin of the solver changes.
    void Translate(glm::vec3 offset);

#pragma endregion

#pragma region Steps

    // A step of deltaSeconds begins, from where the planes are.
    void BeginStep(float deltaSeconds);

    // Puts each plane a part of its way: 0 is where it was when the step began, 1 where it is when it ends. Returns whether any moved.
    bool Advance(float progress);

    // The planes are where they had to go.
    void EndStep();

#pragma endregion

#pragma region Getters

    // Where they are now: during a step, in its current substep.
    [[nodiscard]] std::span<const Plane> Get() const;

    // Where they are when the step ends.
    [[nodiscard]] std::span<const Plane> GetTargets() const;

    // Of each, during the current step.
    [[nodiscard]] std::span<const Speed> GetSpeeds() const;

#pragma endregion

private:
    std::vector<Plane> _planes{};

    // Where each plane was when the current step began, and where it is at its end: the same place, for the ones that are still.
    std::vector<Plane> _starts{};

    std::vector<Plane> _targets{};

    std::vector<Speed> _speeds{};
};
