#pragma once

#include <cstdint>

/**
 * @brief How much of the scene a culling kept, as GpuScene::ReadCullingCounts() reads it. As a resource: the culling of the
 * ShownCullingViewpoint of the last target drawn with the layer DebugFrustumIntersections, written by DebugPassSystem.
 */
struct CullingCounts {
    // Every instance of the scene, and the ones kept.
    uint32_t Instances{};
    uint32_t KeptInstances{};

    // The triangles of all the instances, and of the ones kept.
    uint64_t Triangles{};
    uint64_t KeptTriangles{};
};
