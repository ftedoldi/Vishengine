#pragma once

#include <cstddef>

/**
 * \brief How much work it is to check particles against the colliders.
 */
namespace VE::ColliderChecks {

/**
 * \brief Finds how many particles a thread checks against all the colliders at once, so that it is worth starting. See
 *  "Several threads" in Docs/Physics.md.
 * \param planeCount How many planes there are.
 * \param solidCount How many solids there are.
 * \return The number of particles, at least 1. The more colliders, the fewer.
 */
[[nodiscard]] std::size_t FindChunkSize(std::size_t planeCount, std::size_t solidCount);

}
