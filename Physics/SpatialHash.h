#pragma once

#include <glm/vec3.hpp>

#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

// Finds the points near a position: space is divided into cubic cells, and each cell is hashed into a table, so that the grid has no
// bounds and costs memory only for the points. Built from scratch with a counting sort: count the points of each slot of the table, add
// the counts up into where each slot begins, then put each point in its place. Everything is a flat array, as on the GPU.
// Two cells may share a slot: a query then also sees the points of the other cell, which the caller tells apart by their distance.
class SpatialHash {
public:
    // Sorts the given points (indices into positions) into cells of cellSize. cellSize must be at least the largest distance that will
    // be asked of ForEachNear().
    void Build(std::span<const glm::vec3> positions, std::span<const uint32_t> points, float cellSize);

    // Calls visit(point) once for every point of the cells within distance of position: the ones within distance, and some more.
    template<typename Visit>
        requires std::invocable<const Visit&, uint32_t>
    void ForEachNear(const glm::vec3 position, const float distance, const Visit& visit) const {
        if (_entries.empty()) {
            return;
        }
        const auto first{_cellOf(position - glm::vec3{distance})};
        const auto last{_cellOf(position + glm::vec3{distance})};
        // A distance that is not larger than a cell covers 3 cells along each axis. They become 4 when the rounding of the two ends puts
        // them one cell further apart: about 2 queries in 100000 for each axis, with a distance of exactly a cell of 0.2, which is
        // what a particle of the largest radius asks. Their slots, each visited once.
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

private:
    // How many cells a query can cover along an axis: see ForEachNear().
    static constexpr int32_t MaxCellsPerAxis{4};

    [[nodiscard]] glm::ivec3 _cellOf(const glm::vec3 position) const {
        return {static_cast<int32_t>(std::floor(position.x * _inverseCellSize)), static_cast<int32_t>(std::floor(position.y * _inverseCellSize)),
                static_cast<int32_t>(std::floor(position.z * _inverseCellSize))};
    }

    [[nodiscard]] uint32_t _slotOf(glm::ivec3 cell) const;

    float _inverseCellSize{1.f};

    // Where the points of each slot begin in _entries, and where the next slot begins: one more element than the slots.
    std::vector<uint32_t> _slotStarts{};

    // The points, sorted by slot.
    std::vector<uint32_t> _entries{};

    // Scratch memory of Build(), kept to avoid allocations: where the next point of each slot goes.
    std::vector<uint32_t> _nextEntries{};
};
