#include "ParticlePaths.h"

#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace {

// In radii of the largest particle. Closer: more points. Further: larger cells.
constexpr float SpacingInRadii{1.f};

// Of the path of a particle. Beyond them they are further apart.
constexpr uint32_t MaxPoints{256};

// Of where a stopped particle goes back to, for each point of its path.
constexpr uint32_t MaxCommonPoints{8};

// Along a path of this length.
uint32_t FindPointCount(const float travel, const float maxRadius) {
    const auto wanted{std::ceil(travel / (SpacingInRadii * maxRadius))};
    return wanted < static_cast<float>(MaxPoints) ? std::max(static_cast<uint32_t>(wanted), 1u) : MaxPoints;
}

}

void ParticlePaths::Build(const SearchedParticles& searched) {
    _findCommonMotion(searched);
    const auto maxHalfSpacing{_samplePaths(searched)};

    // A stopped particle goes back by what most do: its points are along that too.
    const auto commonTravel{glm::length(_commonMotion)};
    _commonPointCount = commonTravel > searched.GetStillTravel() ? std::min(FindPointCount(2.f * commonTravel, searched.MaxRadius), MaxCommonPoints) : 0u;
    const auto commonReach{_commonPointCount > 0 ? commonTravel / static_cast<float>(2 * _commonPointCount) : commonTravel};

    // Two particles that touch going straight are within half a spacing of a point each.
    _straightReach = searched.MaxRadius + 2.f * maxHalfSpacing + 2.f * searched.Slack;
    _stoppedReach = _straightReach + commonReach;
    _loose.Hash.Build(_points, _loose.Points, searched.MaxRadius + _stoppedReach);
    _grouped.Hash.Build(_points, _grouped.Points, searched.MaxRadius + _stoppedReach);
}

bool ParticlePaths::HasSeveralPoints() const {
    return _points.size() + 1 > _firstPoints.size();
}

std::span<const glm::vec3> ParticlePaths::GetPoints(const uint32_t index) const {
    return std::span{_points}.subspan(_firstPoints[index], _firstPoints[index + 1] - _firstPoints[index]);
}

float ParticlePaths::GetStraightReach() const {
    return _straightReach;
}

float ParticlePaths::GetStoppedReach() const {
    return _stoppedReach;
}

void ParticlePaths::_findCommonMotion(const SearchedParticles& searched) {
    // The median of each coordinate, of the particles without a group when there are any: they are the ones that look for each other.
    _sortedMotions.clear();
    for (uint32_t index{0}; index < searched.GetCount(); ++index) {
        if (!searched.IsGrouped(index)) {
            _sortedMotions.push_back(searched.Motions[index]);
        }
    }
    if (_sortedMotions.empty()) {
        _sortedMotions.assign(searched.Motions.begin(), searched.Motions.end());
    }
    const auto middle{_sortedMotions.begin() + static_cast<std::ptrdiff_t>(_sortedMotions.size() / 2)};
    for (glm::length_t axis{0}; axis < 3; ++axis) {
        std::ranges::nth_element(_sortedMotions, middle, {}, [axis](const glm::vec3 motion) { return motion[axis]; });
        _commonMotion[axis] = (*middle)[axis];
    }
}

float ParticlePaths::_samplePaths(const SearchedParticles& searched) {
    // A point for a slow particle, several along the path of a fast one.
    const auto count{searched.GetCount()};
    _points.clear();
    _owners.clear();
    _loose.Points.clear();
    _grouped.Points.clear();
    _firstPoints.resize(count + 1);
    auto maxHalfSpacing{0.f};
    for (uint32_t index{0}; index < count; ++index) {
        _firstPoints[index] = static_cast<uint32_t>(_points.size());
        const auto particle{searched.Get(index)};
        const auto motion{particle.Motion - _commonMotion};
        const auto travel{glm::length(motion)};
        const auto pointCount{FindPointCount(travel, searched.MaxRadius)};
        maxHalfSpacing = std::max(maxHalfSpacing, travel / static_cast<float>(2 * pointCount));
        auto& points{particle.Group != 0 ? _grouped.Points : _loose.Points};
        for (uint32_t point{0}; point < pointCount; ++point) {
            points.push_back(static_cast<uint32_t>(_points.size()));
            _points.push_back(particle.Position + motion * ((static_cast<float>(point) + 0.5f) / static_cast<float>(pointCount)));
            _owners.push_back(index);
        }
    }
    _firstPoints[count] = static_cast<uint32_t>(_points.size());
    return maxHalfSpacing;
}
