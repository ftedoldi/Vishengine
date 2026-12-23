#pragma once

#include "Physics/Particles/ParticleRange.h"

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

/**
 * \brief The colors that are taken at each particle. What moves two particles takes one that is free at both, so two of
 *  a color do not move the same particle, but for the serial color. See Docs/Physics.md.
 */
class TakenColors {
public:
    /**
     * \brief Makes room for more particles, with no color taken. The colors of the others stay.
     * \param particleCount How many particles there are. Fewer than before change nothing.
     */
    void GrowTo(std::size_t particleCount);

    /**
     * \brief Frees all the colors at all the particles.
     * \param particleCount How many particles there are now.
     */
    void Reset(std::size_t particleCount);

    /**
     * \brief Frees all the colors at some particles.
     * \param particles The particles. The ones there is no room for yet have no colors to free.
     */
    void Free(ParticleRange particles);

    /**
     * \brief Takes the first color that is free at two particles. At a fixed one, which nothing moves, all are free.
     * \param first The index of a particle.
     * \param second The index of the other.
     * \param inverseMasses 1 / the mass of all the particles, in 1/kg, 0 for the fixed ones.
     * \return The color: VE::Constraint::SerialColor when none is free, VE::Constraint::NoColor when nothing moves, as
     *  between two fixed particles, or a particle and itself.
     */
    [[nodiscard]] uint8_t Take(uint32_t first, uint32_t second, std::span<const float> inverseMasses);

    /**
     * \brief Frees a color that Take() gave. The serial one and no color are left as they are.
     * \param first The index of a particle.
     * \param second The index of the other.
     * \param color The color.
     */
    void GiveBack(uint32_t first, uint32_t second, uint8_t color);

private:
    // For each particle, a bit for each color.
    std::vector<uint64_t> _masks{};
};
