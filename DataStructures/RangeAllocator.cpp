#include "RangeAllocator.h"

#include <algorithm>
#include <cassert>
#include <iterator>

#pragma region Allocation

std::optional<uint32_t> RangeAllocator::Allocate(const uint32_t size) {
    assert(size > 0);
    // First fit: keeps the ranges packed towards the beginning.
    for (auto it{_freeRanges.begin()}; it != _freeRanges.end(); ++it) {
        const auto [offset, freeSize]{*it};
        if (freeSize < size) {
            continue;
        }
        _freeRanges.erase(it);
        if (freeSize > size) {
            _freeRanges.emplace(offset + size, freeSize - size);
        }
        _freeSize -= size;
        return offset;
    }
    return std::nullopt;
}

void RangeAllocator::Free(uint32_t offset, uint32_t size) {
    assert(size > 0 && offset + size <= _capacity);
    _freeSize += size;

    auto next{_freeRanges.lower_bound(offset)};
    assert(next == _freeRanges.end() || offset + size <= next->first);
    if (next != _freeRanges.end() && offset + size == next->first) {
        size += next->second;
        next = _freeRanges.erase(next);
    }
    if (next != _freeRanges.begin()) {
        const auto previous{std::prev(next)};
        assert(previous->first + previous->second <= offset);
        if (previous->first + previous->second == offset) {
            previous->second += size;
            return;
        }
    }
    _freeRanges.emplace(offset, size);
}

#pragma endregion

#pragma region Growth

void RangeAllocator::Grow(const uint32_t newCapacity) {
    assert(newCapacity >= _capacity);
    if (newCapacity == _capacity) {
        return;
    }
    const auto oldCapacity{_capacity};
    _capacity = newCapacity;
    Free(oldCapacity, newCapacity - oldCapacity);
}

uint32_t RangeAllocator::GrowToFit(const uint32_t size) {
    Grow(std::max(_capacity * 2, _capacity + size));
    return _capacity;
}

#pragma endregion

#pragma region Getters

uint32_t RangeAllocator::GetCapacity() const {
    return _capacity;
}

uint32_t RangeAllocator::GetFreeSize() const {
    return _freeSize;
}

std::size_t RangeAllocator::GetFragmentCount() const {
    return _freeRanges.size();
}

#pragma endregion
