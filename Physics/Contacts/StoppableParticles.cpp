#include "StoppableParticles.h"

#include "DataStructures/Plane.h"
#include "Math/Geometry.h"
#include "Physics/Colliders/ColliderChecks.h"
#include "Physics/Colliders/Solid.h"
#include "Threading/ThreadUtils.h"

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
        if (closest < FindBoundingRadius(solidsNow[solid]) + particle.Radius + slack) {
            return true;
        }
    }
    return false;
}

}

StoppableParticles::StoppableParticles(ThreadPool* const threadPool) : _threadPool{threadPool} {}

void StoppableParticles::Find(const CandidateParticles& candidates, const MovingPlanes& planes, const MovingSolids& solids) {
    _motionKinds.resize(candidates.GetCount());
    _stoppables.clear();
    _movingLooseCount = 0;
    _movingGroupedCount = 0;
    const auto findInChunk{[&](const std::size_t begin, const std::size_t end, Findings& findings) {
        findings.Stopped.clear();
        findings.MovingLooseCount = findings.MovingGroupedCount = 0;
        for (auto index{begin}; index < end; ++index) {
            _findMotion(candidates, static_cast<uint32_t>(index), planes, solids, findings);
        }
    }};
    const auto chunkSize{VE::ColliderChecks::FindChunkSize(planes.Get().size(), solids.Get().size())};
    for (const auto& findings : VE::ThreadUtils::CollectFromChunks(_threadPool, candidates.GetCount(), chunkSize, _findings, findInChunk)) {
        _movingLooseCount += findings.MovingLooseCount;
        _movingGroupedCount += findings.MovingGroupedCount;
        for (const auto index : findings.Stopped) {
            Add(candidates, index);
        }
    }
}

void StoppableParticles::Add(const CandidateParticles& candidates, const uint32_t index) {
    if (_motionKinds[index] == MotionKind::Fast && candidates.InverseMasses[candidates.Places[index]] > 0.f) {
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

void StoppableParticles::_findMotion(const CandidateParticles& candidates, const uint32_t index, const MovingPlanes& planes, const MovingSolids& solids,
                                     Findings& findings) {
    const auto particle{candidates.Get(index)};
    const auto stillTravel{candidates.GetStillTravel()};
    if (glm::dot(particle.Motion, particle.Motion) <= stillTravel * stillTravel) {
        _motionKinds[index] = MotionKind::Still;
        return;
    }
    _motionKinds[index] = MotionKind::Fast;
    ++(particle.Group != 0 ? findings.MovingGroupedCount : findings.MovingLooseCount);
    if (ReachesAPlane(particle, planes.Get(), candidates.Slack) || ReachesAPlane(particle, planes.GetTargets(), candidates.Slack) ||
        ReachesASolid(particle, solids, candidates.Slack)) {
        findings.Stopped.push_back(index);
    }
}
