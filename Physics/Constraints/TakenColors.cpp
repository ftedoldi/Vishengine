#include "TakenColors.h"

#include "Physics/Constraints/ConstraintConstants.h"

#include <algorithm>
#include <bit>
#include <limits>

using VE::Constraint::NoColor;
using VE::Constraint::SerialColor;

static_assert(VE::Constraint::ColorCount == std::numeric_limits<uint64_t>::digits);

void TakenColors::GrowTo(const std::size_t particleCount) {
    if (_masks.size() < particleCount) {
        _masks.resize(particleCount, 0);
    }
}

void TakenColors::Reset(const std::size_t particleCount) {
    _masks.assign(particleCount, 0);
}

void TakenColors::Free(const ParticleRange particles) {
    const auto end{std::min<std::size_t>(particles.First + particles.Count, _masks.size())};
    for (std::size_t i{particles.First}; i < end; ++i) {
        _masks[i] = 0;
    }
}

uint8_t TakenColors::Take(const uint32_t first, const uint32_t second, const std::span<const float> inverseMasses) {
    const auto movesFirst{inverseMasses[first] > 0.f};
    const auto movesSecond{inverseMasses[second] > 0.f};
    if (first == second || (!movesFirst && !movesSecond)) {
        return NoColor;
    }
    const auto taken{(movesFirst ? _masks[first] : 0) | (movesSecond ? _masks[second] : 0)};
    // The first that is free at both: as many as the bits that are set before the first that is not.
    const auto color{static_cast<uint8_t>(std::min(std::countr_one(taken), int{SerialColor}))};
    if (movesFirst) {
        _masks[first] |= uint64_t{1} << color;
    }
    if (movesSecond) {
        _masks[second] |= uint64_t{1} << color;
    }
    return color;
}

void TakenColors::GiveBack(const uint32_t first, const uint32_t second, const uint8_t color) {
    // Not the serial one, which others may have there. (A fixed particle has no colors to give back.)
    if (color < SerialColor) {
        _masks[first] &= ~(uint64_t{1} << color);
        _masks[second] &= ~(uint64_t{1} << color);
    }
}
