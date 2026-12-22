#pragma once

#include <compare>
#include <cstdint>

/**
 * \brief Refers to something that a store keeps. A handle to something that has been removed is recognized, even if
 *  something else took its place.
 * \tparam T The type of what the handle refers to.
 */
template<typename T>
struct Handle {
    /**
     * \brief The index of a handle that refers to nothing.
     */
    static constexpr uint32_t NullIndex{static_cast<uint32_t>(-1)};

    /**
     * \brief The place in the store. The places of what is removed are used again, so the indices stay small.
     */
    uint32_t Index{NullIndex};

    /**
     * \brief Which of the things that have been in that place.
     */
    uint32_t Generation{0};

    /**
     * \brief Tells whether the handle refers to something, which may have been removed.
     * \return Whether the handle is not null.
     */
    [[nodiscard]] explicit operator bool() const;

    auto operator<=>(const Handle&) const = default;
};

template<typename T>
Handle<T>::operator bool() const {
    return Index != NullIndex;
}
