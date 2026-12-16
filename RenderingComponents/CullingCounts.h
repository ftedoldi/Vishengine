#pragma once

#include <cstdint>

/**
 * @brief How much of the scene a culling kept, as GpuScene::ReadCullingCounts() reads it. As a resource: the culling shown in the
 * last target drawn with the layer DebugFrustumIntersections (see DebugView), written by DebugPassSystem.
 */
struct CullingCounts {
    // Every instance that the layer of the culling draws, and the ones kept.
    uint32_t Instances{};
    uint32_t KeptInstances{};

    // The triangles of all the instances, and of the ones kept.
    uint64_t Triangles{};
    uint64_t KeptTriangles{};
};
