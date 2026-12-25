#pragma once

#include <cstdint>

/**
 * \brief How much of the scene a culling kept. As a resource, it is of the culling that a debug view showed last.
 */
struct CullingCounts {
    /**
     * \brief Every instance that the layer of the culling draws.
     */
    uint32_t Instances{};
    uint32_t KeptInstances{};

    /**
     * \brief The triangles of all the instances.
     */
    uint64_t Triangles{};
    uint64_t KeptTriangles{};
};
