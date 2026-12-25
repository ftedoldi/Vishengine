#pragma once

#include "Physics/Constraints/ColorSort.h"
#include "Physics/Constraints/TakenColors.h"
#include "Physics/Contacts/CandidateContacts.h"

#include <cstdint>
#include <span>
#include <vector>

/**
 * \brief The pairs of particles of a step, each with a color: two of a color do not move the same particle, but for the
 *  serial color. See Docs/Physics.md.
 */
class ColoredPairs {
public:
    /**
     * \brief Gives each pair a color. The pairs of before are forgotten.
     * \param pairs The pairs. They are copied.
     * \param inverseMasses 1 / the mass of all the particles, in 1/kg, 0 for the fixed ones.
     */
    void Set(std::span<const CandidatePair> pairs, std::span<const float> inverseMasses);

    /**
     * \brief Gives the pairs of a color.
     * \param color The color, less than VE::Constraint::ColorCount.
     * \return The pairs, none when no one has the color. Valid until Set() is called again.
     */
    [[nodiscard]] std::span<const CandidatePair> GetColor(uint32_t color) const;

    /**
     * \brief Tells how many colors the pairs have.
     * \return One more than the largest color of a pair, 0 when there are no pairs.
     */
    [[nodiscard]] uint32_t GetColorCount() const;

private:
    std::vector<CandidatePair> _sorted{};

    VE::ColorSort::ColorStarts _colorStarts{};

    // Scratch memory of Set().
    std::vector<uint8_t> _colors{};

    TakenColors _takenColors{};
};
