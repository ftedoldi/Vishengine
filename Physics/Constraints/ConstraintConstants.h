#pragma once

#include <cstdint>

/**
 * \brief The colors of the distance constraints. See Docs/Physics.md.
 */
namespace VE::Constraint {

/**
 * \brief The color of the constraints that found all the others taken at their particles. They are solved one by one.
 */
constexpr uint8_t SerialColor{63};

/**
 * \brief How many colors there are, with the serial one.
 */
constexpr uint32_t ColorCount{SerialColor + 1u};

/**
 * \brief What a constraint that moves nothing has instead of a color: one between two fixed particles, or a free
 *  place.
 */
constexpr uint8_t NoColor{255};

}
