#pragma once

#include "Physics/Constraints/ConstraintConstants.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <numeric>
#include <span>
#include <vector>

/**
 * \brief Puts the elements of a color next to each other. See Docs/Physics.md.
 */
namespace VE::ColorSort {

/**
 * \brief Where each color begins: the elements of a color c go from [c] to [c + 1]. The last is where the elements end.
 */
using ColorStarts = std::array<uint32_t, Constraint::ColorCount + 1>;

/**
 * \brief Sorts elements by their color. The ones of a color stay in the order they had.
 * \tparam Element What is sorted. It can be copied.
 * \param elements The elements. They are not changed.
 * \param colors The color of each. The ones with VE::Constraint::NoColor are left out.
 * \param sorted Where the sorted elements are written. What was there is lost.
 * \return Where each color begins in the sorted elements.
 */
template<typename Element>
[[nodiscard]] ColorStarts Sort(std::span<const Element> elements, std::span<const uint8_t> colors, std::vector<Element>& sorted);

}

template<typename Element>
VE::ColorSort::ColorStarts VE::ColorSort::Sort(const std::span<const Element> elements, const std::span<const uint8_t> colors, std::vector<Element>& sorted) {
    // A counting sort: how many of each color, where each color begins, then each element in its place.
    ColorStarts starts{};
    for (const auto color : colors) {
        if (color != Constraint::NoColor) {
            ++starts[color + 1];
        }
    }
    std::partial_sum(starts.begin(), starts.end(), starts.begin());
    sorted.resize(starts.back());
    auto next{starts};
    for (std::size_t i{0}; i < elements.size(); ++i) {
        if (const auto color{colors[i]}; color != Constraint::NoColor) {
            sorted[next[color]++] = elements[i];
        }
    }
    return starts;
}
