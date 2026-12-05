#pragma once

#include <glm/vec3.hpp>

#include <cassert>
#include <concepts>
#include <cstdint>
#include <span>
#include <vector>

namespace VE::Kinematic {

// What a kind of collider does when the game moves it: a specialization for each kind, next to it (see MovingPlanes.h,
// MovingSolids.h), as std::hash. What KinematicShape asks of it is what KinematicColliders reads.
template<typename T>
struct Traits;

}

// A kind of collider that the game moves and the physics feels: kinematic, as the physics engines call it.
template<typename T>
concept KinematicShape = std::copyable<T> && std::copyable<typename VE::Kinematic::Traits<T>::Motion> &&
                         requires(const T& start, const T& target, const float part, const glm::vec3 offset, const float seconds) {
    // Where it is a part of the way from start to target: 0 is start, 1 target.
    { VE::Kinematic::Traits<T>::PlaceBetween(start, target, part) } -> std::same_as<T>;

    // Moved by offset, e.g. when the origin of the solver changes.
    { VE::Kinematic::Traits<T>::Translated(start, offset) } -> std::same_as<T>;

    // What it becomes at once when it is told to go to target: what cannot change on the way (a size, a kind), or a target that no
    // place between is on the way to.
    { VE::Kinematic::Traits<T>::PlaceOnMove(start, target) } -> std::same_as<T>;

    // Whether it does not move from start to target. Exact: a collider that is still is exactly where it was put.
    { VE::Kinematic::Traits<T>::IsStill(start, target) } -> std::same_as<bool>;

    // How it moves when it goes from start to target in seconds: what the contacts read of its motion.
    { VE::Kinematic::Traits<T>::MotionBetween(start, target, seconds) } -> std::same_as<typename VE::Kinematic::Traits<T>::Motion>;
};

// The colliders of one kind that the colliding particles of a solver stay out of. One that is moved goes to its new place during
// the next step, a part in each substep: the particles it meets get its motion, instead of being taken out of it as from one that
// jumps there. It only knows where they are, for the solver on the CPU and for the one on the GPU: it pushes nothing.
// A template, not an interface: the colliders of a kind are in an array of their own, and nothing is chosen for each of them.
template<KinematicShape T>
class KinematicColliders {
public:
    using Motion = typename VE::Kinematic::Traits<T>::Motion;

#pragma region Placement

    // Puts them there at once: the particles that are then inside one are taken out of it, not thrown.
    void Set(std::span<const T> colliders);

    // Moves one (its index in the ones set) to target during the next step.
    void Move(uint32_t collider, const T& target);

    // Moves them all by offset, e.g. when the origin of the solver changes.
    void Translate(glm::vec3 offset);

#pragma endregion

#pragma region Steps

    // A step of deltaSeconds begins, from where they are.
    void BeginStep(float deltaSeconds);

    // Puts each a part of its way: 0 is where it was when the step began, 1 where it is when it ends. Returns whether any moved.
    bool Advance(float progress);

    // They are where they had to go.
    void EndStep();

#pragma endregion

#pragma region Getters

    // Where they are now: during a step, in its current substep.
    [[nodiscard]] std::span<const T> Get() const;

    // Where they are when the step ends.
    [[nodiscard]] std::span<const T> GetTargets() const;

    // How each moves during the current step: still, out of a step.
    [[nodiscard]] std::span<const Motion> GetMotions() const;

#pragma endregion

private:
    using Traits = VE::Kinematic::Traits<T>;

    std::vector<T> _colliders{};

    // Where each was when the current step began, and where it is at its end: the same place, for the ones that are still.
    std::vector<T> _starts{};

    std::vector<T> _targets{};

    std::vector<Motion> _motions{};
};

#pragma region Placement

template<KinematicShape T>
void KinematicColliders<T>::Set(const std::span<const T> colliders) {
    _colliders.assign(colliders.begin(), colliders.end());
    _targets = _colliders;
    _motions.assign(_colliders.size(), Motion{});
}

template<KinematicShape T>
void KinematicColliders<T>::Move(const uint32_t collider, const T& target) {
    assert(collider < _colliders.size());
    _targets[collider] = target;
    _colliders[collider] = Traits::PlaceOnMove(_colliders[collider], target);
}

template<KinematicShape T>
void KinematicColliders<T>::Translate(const glm::vec3 offset) {
    for (auto* const colliders : {&_colliders, &_targets}) {
        for (auto& collider : *colliders) {
            collider = Traits::Translated(collider, offset);
        }
    }
}

#pragma endregion

#pragma region Steps

template<KinematicShape T>
void KinematicColliders<T>::BeginStep(const float deltaSeconds) {
    _starts = _colliders;
    _motions.resize(_colliders.size());
    for (auto collider{0uz}; collider < _colliders.size(); ++collider) {
        _motions[collider] = Traits::MotionBetween(_starts[collider], _targets[collider], deltaSeconds);
    }
}

template<KinematicShape T>
bool KinematicColliders<T>::Advance(const float progress) {
    auto hasMoved{false};
    for (auto collider{0uz}; collider < _colliders.size(); ++collider) {
        // One that is still stays exactly where it was put: both are assigned, not computed.
        if (!Traits::IsStill(_starts[collider], _targets[collider])) {
            _colliders[collider] = Traits::PlaceBetween(_starts[collider], _targets[collider], progress);
            hasMoved = true;
        }
    }
    return hasMoved;
}

template<KinematicShape T>
void KinematicColliders<T>::EndStep() {
    _colliders = _targets;
    _motions.assign(_colliders.size(), Motion{});
}

#pragma endregion

#pragma region Getters

template<KinematicShape T>
std::span<const T> KinematicColliders<T>::Get() const {
    return _colliders;
}

template<KinematicShape T>
std::span<const T> KinematicColliders<T>::GetTargets() const {
    return _targets;
}

template<KinematicShape T>
auto KinematicColliders<T>::GetMotions() const -> std::span<const Motion> {
    return _motions;
}

#pragma endregion
