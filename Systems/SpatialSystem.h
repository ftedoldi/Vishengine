#pragma once

#include "Core/ThreadPool.h"
#include "DataStructures/Box.h"

#include <entt/entt.hpp>

#include <vector>

// Keeps the octree in sync with the scene. (The destroyed entities leave it right away, see RegistryBindings.)
// Only the applications that query the octree run it: the editor, to pick what has no mesh. A game does not pay for it.
// A class for the thread pool, which computes the boxes of the moved entities, and the memory it computes them in.
// reads: BoundingBox, WorldTransform, TransformChanges (resource)
// writes: OctreeLocation, Octree (resource), SpatialCandidates (emptied)
class SpatialSystem {
public:
    // Null: everything runs in the calling thread.
    explicit SpatialSystem(ThreadPool* threadPool = nullptr);

#pragma region Update

    // Creates the octree, if needed, and inserts the whole scene. The world transforms must be up to date, and
    // RegistryBindings::ConnectOctree() called.
    static void Init(entt::registry& registry);

    void Update(entt::registry& registry);

#pragma endregion

private:
    ThreadPool* _threadPool{};

    // Scratch memory: the world boxes of the moved entities, in the order of TransformChanges.
    std::vector<Box> _bounds{};
};
