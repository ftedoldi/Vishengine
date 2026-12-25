#pragma once

#include <glm/vec3.hpp>

#include <cassert>
#include <concepts>
#include <cstdint>
#include <span>
#include <vector>

namespace VE::Kinematic {

/**
 * \brief What a kind of collider does when it is moved: written for each kind, next to it. KinematicShape says what it
 *  has.
 * \tparam T The kind of collider.
 */
template<typename T>
struct Traits;

}

/**
 * \brief A kind of collider that can be moved: a value whose VE::Kinematic::Traits have the functions below.
 * \tparam T The kind of collider.
 */
template<typename T>
concept KinematicShape = std::copyable<T> && std::copyable<typename VE::Kinematic::Traits<T>::Velocity> &&
                         requires(const T& start, const T& target, const float part, const glm::vec3 offset, const float seconds) {
    // Where it is a part of the way from start to target: 0 is start, 1 target.
    { VE::Kinematic::Traits<T>::PlaceBetween(start, target, part) } -> std::same_as<T>;

    // Moved by offset, e.g. when the origin of the solver changes.
    { VE::Kinematic::Traits<T>::Translated(start, offset) } -> std::same_as<T>;

    // What it becomes at once when told to go to target: what cannot change on the way.
    { VE::Kinematic::Traits<T>::PlaceOnMove(start, target) } -> std::same_as<T>;

    // Exact: a still collider is exactly where it was put.
    { VE::Kinematic::Traits<T>::IsStill(start, target) } -> std::same_as<bool>;

    // How fast it goes, for the contacts.
    { VE::Kinematic::Traits<T>::VelocityBetween(start, target, seconds) } -> std::same_as<typename VE::Kinematic::Traits<T>::Velocity>;
};

/**
 * \brief Colliders of one kind that the game moves: one that is moved gets there during the next step, so that the
 *  particles it meets get its motion. It tells where they are, and pushes nothing. See Docs/Physics.md.
 * \tparam T The kind of the colliders.
 */
template<KinematicShape T>
class KinematicColliders {
public:
    /**
     * \brief How fast a collider goes during a step.
     */
    using Velocity = VE::Kinematic::Traits<T>::Velocity;

#pragma region Placement

    /**
     * \brief Replaces the colliders. They are there at once: the particles that are then inside are taken out, not
     *  thrown.
     * \param colliders The colliders, in the space of the solver.
     */
    void Set(std::span<const T> colliders);

    /**
     * \brief Sends a collider somewhere. It gets there during the next step.
     * \param collider The index of the collider, in the order they were set.
     * \param target Where the collider goes, in the space of the solver. What cannot change on the way changes at
     *  once.
     */
    void Move(uint32_t collider, const T& target);

    /**
     * \brief Moves all the colliders at once, with the places they are sent to, e.g. when the origin of the solver
     *  changes.
     * \param offset How far they go, in meters.
     */
    void Translate(glm::vec3 offset);

#pragma endregion

#pragma region Steps

    /**
     * \brief Begins a step, from where the colliders are.
     * \param deltaSeconds The time that passes in the step, in seconds, more than 0.
     */
    void BeginStep(float deltaSeconds);

    /**
     * \brief Puts the colliders that were sent somewhere a part of their way. It is for a step that has begun.
     * \param progress The part of the step that is done: 0 at its start, 1 at its end.
     * \return Whether any collider moved.
     */
    bool Advance(float progress);

    /**
     * \brief Ends the step: the colliders are where they were sent, and are still.
     */
    void EndStep();

#pragma endregion

#pragma region Getters

    /**
     * \brief Tells where the colliders are now, also during a step.
     * \return The colliders, in the order they were set. Valid until they are set again.
     */
    [[nodiscard]] std::span<const T> Get() const;

    /**
     * \brief Tells where the colliders are at the end of the step.
     * \return The colliders, in the order they were set. Valid until they are set again.
     */
    [[nodiscard]] std::span<const T> GetTargets() const;

    /**
     * \brief Tells how the colliders move during the step.
     * \return The motion of each collider. When no step is under way they are all still. Valid until they are set
     *  again.
     */
    [[nodiscard]] std::span<const Velocity> GetVelocities() const;

#pragma endregion

private:
    using Traits = VE::Kinematic::Traits<T>;

    std::vector<T> _colliders{};

    std::vector<T> _starts{};

    std::vector<T> _targets{};

    std::vector<Velocity> _velocities{};
};

#pragma region Placement

template<KinematicShape T>
void KinematicColliders<T>::Set(const std::span<const T> colliders) {
    _colliders.assign(colliders.begin(), colliders.end());
    _targets = _colliders;
    _velocities.assign(_colliders.size(), Velocity{});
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
    _velocities.resize(_colliders.size());
    for (auto collider{0uz}; collider < _colliders.size(); ++collider) {
        _velocities[collider] = Traits::VelocityBetween(_starts[collider], _targets[collider], deltaSeconds);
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
    _velocities.assign(_colliders.size(), Velocity{});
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
auto KinematicColliders<T>::GetVelocities() const -> std::span<const Velocity> {
    return _velocities;
}

#pragma endregion
