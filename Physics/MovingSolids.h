#pragma once

#include "Physics/Solid.h"

#include <glm/vec3.hpp>

#include <cstdint>
#include <span>
#include <vector>

// The solids that the colliding particles of a solver stay out of. A solid that is moved goes to its new place during the next step,
// a part in each substep, as the planes of MovingPlanes do: the particles it meets get its motion, and the ones that lie on it are
// carried by it.
// It only knows where the solids are, for the solver on the CPU and for the one on the GPU: it pushes nothing.
class MovingSolids {
public:
    // How a solid moves during the current step: its center, and around it (the axis it turns around, as long as the angle it
    // turns by in a second, in radians). A point of it goes at Velocity + cross(AngularVelocity, point - center).
    struct Motion {
        glm::vec3 Velocity{0.f};
        glm::vec3 AngularVelocity{0.f};
    };

#pragma region Placement

    // Puts them there at once: the particles that are then inside a solid are taken out of it, not thrown.
    void Set(std::span<const Solid> solids);

    // Moves a solid (its index in the ones set) to where target is, during the next step. It becomes as large as target, and a
    // sphere or a box as it is, at once.
    void Move(uint32_t solid, const Solid& target);

    // Moves them all by offset, e.g. when the origin of the solver changes.
    void Translate(glm::vec3 offset);

#pragma endregion

#pragma region Steps

    // A step of deltaSeconds begins, from where the solids are.
    void BeginStep(float deltaSeconds);

    // Puts each solid a part of its way: 0 is where it was when the step began, 1 where it is when it ends. Returns whether any moved.
    bool Advance(float progress);

    // The solids are where they had to go.
    void EndStep();

#pragma endregion

#pragma region Getters

    // Where they are now: during a step, in its current substep.
    [[nodiscard]] std::span<const Solid> Get() const;

    // Where they are when the step ends.
    [[nodiscard]] std::span<const Solid> GetTargets() const;

    // Of each, during the current step.
    [[nodiscard]] std::span<const Motion> GetMotions() const;

#pragma endregion

private:
    std::vector<Solid> _solids{};

    // Where each solid was when the current step began, and where it is at its end: the same place, for the ones that are still.
    std::vector<Solid> _starts{};

    std::vector<Solid> _targets{};

    std::vector<Motion> _motions{};
};
