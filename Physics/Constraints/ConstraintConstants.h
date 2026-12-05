#pragma once

#include <cstdint>

// The colors of the distance constraints, shared by ColoredConstraints, both solvers and the tests. See Docs/Physics.md.
namespace VE::Constraint {

// Of the constraints that found all the other colors taken (a particle that more than 63 move): solved one by one. The last of
// the 64 bits that ColoredConstraints keeps for each particle.
constexpr uint8_t SerialColor{63};

// The serial one included.
constexpr uint32_t ColorCount{SerialColor + 1u};

// Of a constraint that moves nothing: between two fixed particles, or a free place.
constexpr uint8_t NoColor{255};

}
