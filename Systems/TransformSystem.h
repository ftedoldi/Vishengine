#pragma once

#include "Coordinates/Transform.h"
#include "Threading/ThreadPool.h"

#include "entt/entt.hpp"

#include <concepts>
#include <cstddef>
#include <vector>

/**
 * \brief Computes where the entities are in the world, and how the viewpoints see it, from the transforms relative to
 *  the parents.
 */
// reads: RelativeTransform, Relationship, MeshNode, DirectionalLight
// writes: WorldTransform (patched, for the mesh entities), ViewTransform (not of the directional lights), TransformChanges (resource),
//         TransformDirtyFlag (cleared)
class TransformSystem {
public:
    /**
     * \brief Makes the system.
     * \param threadPool The threads that share the large updates, null to do everything in the calling thread. It
     *  outlives the system.
     */
    explicit TransformSystem(ThreadPool* threadPool = nullptr);

#pragma region Update

    /**
     * \brief Computes all the world transforms, as for a scene that has just been loaded.
     * \param registry The registry of the scene.
     */
    void Init(entt::registry& registry);

    /**
     * \brief Computes the world transforms of the entities that moved and of what is under them, and lists these in
     *  TransformChanges.
     * \param registry The registry of the scene.
     */
    void Update(entt::registry& registry);

#pragma endregion

private:
    // What a chunk of a parallel loop produces: the registry signals are left to the calling thread.
    struct ChunkOutput {
        // The next entities to update.
        std::vector<entt::entity> Entities{};
        std::vector<entt::entity> ChangedMeshes{};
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

