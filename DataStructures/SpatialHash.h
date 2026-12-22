#pragma once

#include <glm/vec3.hpp>

#include <algorithm>
#include <array>
#include <cassert>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

/**
 * \brief Finds the points near a position. See Docs/Physics.md.
 */
class SpatialHash {
public:
    /**
     * \brief Takes the points to look among, in place of the ones it had.
     * \param positions The positions, which are not kept.
     * \param points The points to look among, as indices into positions.
     * \param cellSize The largest distance that ForEachNear() is asked for, or more. More than 0.
     */
    void Build(std::span<const glm::vec3> positions, std::span<const uint32_t> points, float cellSize);

    /**
     * \brief Calls a function once for each point near a position. Some of the points are further than asked.
     * \tparam Visit A callable that takes the index of a point.
     * \param position The position to look around.
     * \param distance How far to look, not more than the cell size of Build().
     * \param visit Gets each point, as its index into the positions of Build().
     */
    template<typename Visit>
        requires std::invocable<const Visit&, uint32_t>
    void ForEachNear(glm::vec3 position, float distance, const Visit& visit) const;

private:
    // How many cells a query can cover along an axis: see ForEachNear().
    static constexpr int32_t MaxCellsPerAxis{4};

    [[nodiscard]] glm::ivec3 _cellOf(glm::vec3 position) const;

    [[nodiscard]] uint32_t _slotOf(glm::ivec3 cell) const;

    float _inverseCellSize{1.f};

    // Where each slot begins in _entries, and one more.
    std::vector<uint32_t> _slotStarts{};

    // The points, sorted by slot.
    std::vector<uint32_t> _entries{};

    // Scratch memory of Build().
    std::vector<uint32_t> _nextEntries{};
};

template<typename Visit>
    requires std::invocable<const Visit&, uint32_t>
void SpatialHash::ForEachNear(const glm::vec3 position, const float distance, const Visit& visit) const {
    if (_entries.empty()) {
        return;
    }
    const auto first{_cellOf(position - glm::vec3{distance})};
    const auto last{_cellOf(position + glm::vec3{distance})};
    // 3 cells along each axis, 4 when rounding puts the ends one cell further apart. Each slot visited once.
    assert(last.x - first.x < MaxCellsPerAxis && last.y - first.y < MaxCellsPerAxis && last.z - first.z < MaxCellsPerAxis);
    std::array<uint32_t, MaxCellsPerAxis * MaxCellsPerAxis * MaxCellsPerAxis> slots{};
    auto slotCount{0uz};
    for (auto x{first.x}; x <= last.x; ++x) {
        for (auto y{first.y}; y <= last.y; ++y) {
            for (auto z{first.z}; z <= last.z; ++z) {
                const auto slot{_slotOf({x, y, z})};
                // Most slots are empty where the points are few: they are not worth remembering.
                if (_slotStarts[slot] != _slotStarts[slot + 1] && !std::ranges::contains(std::span{slots}.first(slotCount), slot)) {
                    slots[slotCount++] = slot;
                }
            }
        }
    }
    for (auto i{0uz}; i < slotCount; ++i) {
        for (auto entry{_slotStarts[slots[i]]}; entry < _slotStarts[slots[i] + 1]; ++entry) {
            visit(_entries[entry]);
        }
    }
}
