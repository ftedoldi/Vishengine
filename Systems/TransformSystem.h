#pragma once

#include "Coordinates/Transform.h"

#include "entt/entt.hpp"

#include <concepts>
#include <cstddef>
#include <vector>

class ThreadPool;

// Computes the world transforms. With a thread pool, large updates are split among its threads.
// reads: RelativeTransform, Relationship, MeshNode, BoundingBox, DirectionalLight
// writes: WorldTransform (patched, for the mesh entities), WorldBoundingBox, ViewTransform (not of the directional lights),
//         TransformChanges (resource), TransformDirtyFlag (cleared)
class TransformSystem {
public:
    explicit TransformSystem(ThreadPool* threadPool = nullptr);

    void Init(entt::registry& registry);

    void Update(entt::registry& registry);

private:
    // What a chunk of a parallel loop produces: the registry signals and the new components are left to the calling thread.
    struct ChunkOutput {
        // The next entities to update.
        std::vector<entt::entity> Entities{};
        std::vector<entt::entity> ChangedMeshes{};
        std::vector<entt::entity> WithoutWorldBoundingBox{};
    };

    // Calls function(begin, end, chunk output) for chunks of [0, count), then moves the Entities of the chunks, in order, to
    // the end of _updatedEntities. The other outputs are kept.
    template<typename Function>
        requires std::invocable<const Function&, std::size_t, std::size_t, ChunkOutput&>
    void _forEachChunk(std::size_t count, const Function& function);

    // Updates _updatedEntities, which must contain the top-most entities to update, and adds their subtrees to it.
    void _propagate(entt::registry& registry);

    // Null: everything runs in the calling thread.
    ThreadPool* _threadPool{};

    // Scratch memory: entities updated in the current frame. Kept from frame to frame to avoid allocations, as the outputs.
    std::vector<entt::entity> _updatedEntities{};

    std::vector<ChunkOutput> _chunkOutputs{};
};

