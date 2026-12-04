#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>

// Hands out contiguous ranges of [0, capacity), e.g. parts of a GPU buffer shared by many objects. It only does the
// bookkeeping: it does not own any memory.
class RangeAllocator {
public:
#pragma region Allocation

    // The offset of a free range of the given size, or nothing when there is none large enough.
    [[nodiscard]] std::optional<uint32_t> Allocate(uint32_t size);

    // Gives back a range returned by Allocate().
    void Free(uint32_t offset, uint32_t size);

#pragma endregion

#pragma region Growth

    // Makes the space between the current and the new capacity available.
    void Grow(uint32_t newCapacity);

    // Grows so that size more fit at the end, at least doubling the capacity: a few large growths rather than many small ones.
    // Returns the new capacity.
    uint32_t GrowToFit(uint32_t size);

#pragma endregion

#pragma region Getters

    [[nodiscard]] uint32_t GetCapacity() const;

    [[nodiscard]] uint32_t GetFreeSize() const;

    // Number of separate free ranges.
    [[nodiscard]] std::size_t GetFragmentCount() const;

#pragma endregion

private:
    // Size of every free range by offset. Adjacent free ranges are always merged.
    std::map<uint32_t, uint32_t> _freeRanges{};

    uint32_t _capacity{0};

    uint32_t _freeSize{0};
};
