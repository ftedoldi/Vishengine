#pragma once

#include <glm/vec3.hpp>

#include <cassert>
#include <concepts>
#include <cstdint>
#include <span>
#include <vector>

namespace VE::Kinematic {

// Specialized next to each kind (MovingPlanes.h, MovingSolids.h), as std::hash.
template<typename T>
struct Traits;

}

template<typename T>
concept KinematicShape = std::copyable<T> && std::copyable<typename VE::Kinematic::Traits<T>::Motion> &&
                         requires(const T& start, const T& target, const float part, const glm::vec3 offset, const float seconds) {
    // Where it is a part of the way from start to target: 0 is start, 1 target.
    { VE::Kinematic::Traits<T>::PlaceBetween(start, target, part) } -> std::same_as<T>;

    // Moved by offset, e.g. when the origin of the solver changes.
    { VE::Kinematic::Traits<T>::Translated(start, offset) } -> std::same_as<T>;

    // What it becomes at once when told to go to target: what cannot change on the way.
    { VE::Kinematic::Traits<T>::PlaceOnMove(start, target) } -> std::same_as<T>;

    // Exact: a still collider is exactly where it was put.
    { VE::Kinematic::Traits<T>::IsStill(start, target) } -> std::same_as<bool>;

    // What the contacts read of its motion.
    { VE::Kinematic::Traits<T>::MotionBetween(start, target, seconds) } -> std::same_as<typename VE::Kinematic::Traits<T>::Motion>;
};

// Colliders of one kind that the game moves: one that is moved gets there during the next step, so the particles it meets
// get its motion. Knows where they are; pushes nothing. See Docs/Physics.md.
template<KinematicShape T>
class KinematicColliders {
public:
    using Motion = typename VE::Kinematic::Traits<T>::Motion;

#pragma region Placement

    // Put there at once: the particles inside are taken out, not thrown.
    void Set(std::span<const T> colliders);

    // index: in the ones set.
    void Move(uint32_t collider, const T& target);

    void Translate(glm::vec3 offset);

#pragma endregion

#pragma region Steps

    // A step of deltaSeconds begins, from where they are.
    void BeginStep(float deltaSeconds);

    // part: 0 at the start of the step, 1 at its end. Returns whether any moved.
    bool Advance(float progress);

    void EndStep();

#pragma endregion

#pragma region Getters

    // In the current substep.
    [[nodiscard]] std::span<const T> Get() const;

    // At the end of the step.
    [[nodiscard]] std::span<const T> GetTargets() const;

    // Still, out of a step.
    [[nodiscard]] std::span<const Motion> GetMotions() const;

#pragma endregion

private:
    using Traits = VE::Kinematic::Traits<T>;

    std::vector<T> _colliders{};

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
        // Assigned, not computed: exactly where it was put.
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
