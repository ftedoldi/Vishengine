#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>

/**
 * \brief Hands out contiguous ranges of [0, capacity), e.g. parts of a buffer that many objects share. It owns no
 *  memory: it only knows which places are taken.
 */
class RangeAllocator {
public:
#pragma region Allocation

    /**
     * \brief Takes a range.
     * \param size The size of the range, more than 0.
     * \return Where the range begins, nothing when there is no free one that is large enough.
     */
    [[nodiscard]] std::optional<uint32_t> Allocate(uint32_t size);

    /**
     * \brief Gives back a range, which can then be taken again.
     * \param offset Where the range begins, as Allocate() told.
     * \param size The size that was asked of Allocate().
     */
    void Free(uint32_t offset, uint32_t size);

#pragma endregion

#pragma region Growth

    /**
     * \brief Adds free places at the end.
     * \param newCapacity The new capacity, not less than the current one.
     */
    void Grow(uint32_t newCapacity);

    /**
     * \brief Adds free places at the end for a range that does not fit. The capacity at least doubles, so that this is
     *  seldom needed.
     * \param size The size of the range.
     * \return The new capacity.
     */
    uint32_t GrowToFit(uint32_t size);

#pragma endregion

#pragma region Getters

    /**
     * \brief Tells how many places there are, free and taken.
     * \return The capacity.
     */
    [[nodiscard]] uint32_t GetCapacity() const;

    /**
     * \brief Tells how many places are free.
     * \return The number of free places, which may be far apart.
     */
    [[nodiscard]] uint32_t GetFreeSize() const;

    /**
     * \brief Tells where the taken places end, for who walks them.
     * \return One past the last taken place: from there to the capacity everything is free.
     */
    [[nodiscard]] uint32_t GetUsedEnd() const;

    /**
     * \brief Tells in how many pieces the free places are.
     * \return The number of separate free ranges.
     */
    [[nodiscard]] std::size_t GetFragmentCount() const;

#pragma endregion

private:
    // Size of every free range by offset. Adjacent free ranges are always merged.
    std::map<uint32_t, uint32_t> _freeRanges{};

    uint32_t _capacity{0};

    uint32_t _freeSize{0};
};
