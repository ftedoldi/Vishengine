#include "SpatialHash.h"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <numeric>

void SpatialHash::Build(const std::span<const glm::vec3> positions, const std::span<const uint32_t> points, const float cellSize) {
    assert(cellSize > 0.f);
    _inverseCellSize = 1.f / cellSize;
    // Twice as many slots as points: few cells share one.
    const auto slotCount{std::max(2uz * points.size(), 1uz)};
    _slotStarts.assign(slotCount + 1, 0);
    _entries.resize(points.size());

    for (const auto point : points) {
        ++_slotStarts[_slotOf(_cellOf(positions[point])) + 1];
    }
    std::partial_sum(_slotStarts.begin(), _slotStarts.end(), _slotStarts.begin());

    _nextEntries.assign(_slotStarts.begin(), _slotStarts.end() - 1);
    for (const auto point : points) {
        _entries[_nextEntries[_slotOf(_cellOf(positions[point]))]++] = point;
    }
}

glm::ivec3 SpatialHash::_cellOf(const glm::vec3 position) const {
    return {static_cast<int32_t>(std::floor(position.x * _inverseCellSize)), static_cast<int32_t>(std::floor(position.y * _inverseCellSize)),
            static_cast<int32_t>(std::floor(position.z * _inverseCellSize))};
}

uint32_t SpatialHash::_slotOf(const glm::ivec3 cell) const {
    // Large primes, multiplied as unsigned numbers, which wrap around instead of overflowing.
    const auto hash{(static_cast<uint32_t>(cell.x) * 92837111u) ^ (static_cast<uint32_t>(cell.y) * 689287499u) ^ (static_cast<uint32_t>(cell.z) * 283923481u)};
    return hash % static_cast<uint32_t>(_slotStarts.size() - 1);
}
