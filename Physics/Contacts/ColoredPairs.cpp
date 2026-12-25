#include "ColoredPairs.h"

#include <algorithm>

void ColoredPairs::Set(const std::span<const CandidatePair> pairs, const std::span<const float> inverseMasses) {
    _takenColors.Reset(inverseMasses.size());
    _colors.resize(pairs.size());
    std::ranges::transform(pairs, _colors.begin(), [&](const CandidatePair& pair) { return _takenColors.Take(pair.First, pair.Second, inverseMasses); });
    _colorStarts = VE::ColorSort::Sort(pairs, _colors, _sorted);
}

std::span<const CandidatePair> ColoredPairs::GetColor(const uint32_t color) const {
    return std::span{_sorted}.subspan(_colorStarts[color], _colorStarts[color + 1] - _colorStarts[color]);
}

uint32_t ColoredPairs::GetColorCount() const {
    // Where the last one ends, the pairs end.
    return static_cast<uint32_t>(std::ranges::lower_bound(_colorStarts, _colorStarts.back()) - _colorStarts.begin());
}
