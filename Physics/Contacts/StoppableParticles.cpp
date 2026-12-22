#include "StoppableParticles.h"

#include "DataStructures/Plane.h"
#include "Math/Geometry.h"
#include "Physics/Colliders/Solid.h"

#include <glm/geometric.hpp>

#include <algorithm>
#include <cstddef>

namespace {

// Where the planes are now, or where they will be.
bool ReachesAPlane(const MovingParticle& particle, const std::span<const Plane> planes, const float slack) {
    return std::ranges::any_of(planes, [&](const Plane& plane) {
        const auto start{glm::dot(plane.Normal, particle.Position)};
        return std::min(start, start + glm::dot(plane.Normal, particle.Motion)) + plane.Distance < particle.Radius + slack;
    });
}

// Anywhere on the way of the solid.
bool ReachesASolid(const MovingParticle& particle, const MovingSolids& solids, const float slack) {
    const auto solidsNow{solids.Get()};
    const auto targets{solids.GetTargets()};
    for (auto solid{0uz}; solid < solidsNow.size(); ++solid) {
        const auto closest{Math::FindDistanceBetweenSegments(particle.Position, particle.Motion, solidsNow[solid].Position,
                                                             targets[solid].Position - solidsNow[solid].Position)};
        if (closest < FindReach(solidsNow[solid]) + particle.Radius + slack) {
            return true;
        }
    }
    return false;
}

}

void StoppableParticles::Find(const SearchedParticles& searched, const MovingPlanes& planes, const MovingSolids& solids) {
    const auto count{searched.GetCount()};
    const auto stillTravel{searched.GetStillTravel()};
    _motionKinds.resize(count);
    _stoppables.clear();
    _movingLooseCount = 0;
    _movingGroupedCount = 0;
    for (uint32_t index{0}; index < count; ++index) {
        const auto particle{searched.Get(index)};
        if (glm::dot(particle.Motion, particle.Motion) <= stillTravel * stillTravel) {
            _motionKinds[index] = MotionKind::Still;
            continue;
        }
        _motionKinds[index] = MotionKind::Fast;
        ++(particle.Group != 0 ? _movingGroupedCount : _movingLooseCount);
        if (ReachesAPlane(particle, planes.Get(), searched.Slack) || ReachesAPlane(particle, planes.GetTargets(), searched.Slack) ||
            ReachesASolid(particle, solids, searched.Slack)) {
            Add(searched, index);
        }
    }
}

void StoppableParticles::Add(const SearchedParticles& searched, const uint32_t index) {
    if (_motionKinds[index] == MotionKind::Fast && searched.InverseMasses[searched.Places[index]] > 0.f) {
        _motionKinds[index] = MotionKind::Stoppable;
        _stoppables.push_back(index);
    }
}

std::span<const uint32_t> StoppableParticles::Get() const {
    return _stoppables;
}

bool StoppableParticles::IsStill(const uint32_t index) const {
    return _motionKinds[index] == MotionKind::Still;
}

uint32_t StoppableParticles::GetMovingLooseCount() const {
    return _movingLooseCount;
}

uint32_t StoppableParticles::GetMovingGroupedCount() const {
    return _movingGroupedCount;
}
