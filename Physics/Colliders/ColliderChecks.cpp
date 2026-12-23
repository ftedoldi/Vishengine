#include "ColliderChecks.h"

#include <algorithm>

namespace {

// Of a particle with a plane.
constexpr std::size_t ChecksPerChunk{1024};

// How many checks with a plane last as one with a solid.
constexpr std::size_t SolidCheckCost{4};

}

std::size_t VE::ColliderChecks::FindChunkSize(const std::size_t planeCount, const std::size_t solidCount) {
    return std::max(ChecksPerChunk / std::max(planeCount + SolidCheckCost * solidCount, 1uz), 1uz);
}
