#pragma once

#include <compare>
#include <cstdint>

// Refers to something kept by a SlotMap: which slot, and which of the things that have been in that slot. A handle to something that
// has been removed is recognized, even if its slot is in use again.
template<typename T>
struct Handle {
    static constexpr uint32_t NullIndex{static_cast<uint32_t>(-1)};

    uint32_t Index{NullIndex};
    uint32_t Generation{0};

    // Whether it refers to something, that may have been removed.
    [[nodiscard]] explicit operator bool() const;

    auto operator<=>(const Handle&) const = default;
};

template<typename T>
Handle<T>::operator bool() const {
    return Index != NullIndex;
}
