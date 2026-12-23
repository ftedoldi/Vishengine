#pragma once

#include "DataStructures/Box.h"
#include "Threading/ThreadPool.h"

#include <entt/entt.hpp>

#include <vector>

/**
 * \brief Keeps the octree in step with what is new in the scene and with what moves: what is destroyed leaves it by
 *  itself. Only an application that queries the octree needs it.
 */
// reads: BoundingBox, WorldTransform, TransformChanges (resource)
// writes: OctreeLocation, Octree (resource), SpatialCandidates (emptied)
class SpatialSystem {
public:
    /**
     * \brief Makes the system.
     * \param threadPool The threads that share the work, null to do everything in the calling thread. It outlives the
     *  system.
     */
    explicit SpatialSystem(ThreadPool* threadPool = nullptr);

#pragma region Update

    /**
     * \brief Makes the octree, if there is none, and puts the whole scene in it. RegistryBindings::ConnectOctree() is
     *  called before.
     * \param registry The registry of the scene. Its world transforms are up to date.
     */
    static void Init(entt::registry& registry);

    /**
     * \brief Adds to the octree what is new, and moves what the last update of TransformSystem moved. It does nothing
     *  before Init().
     * \param registry The registry of the scene.
     */
    void Update(entt::registry& registry);

#pragma endregion

private:
    ThreadPool* _threadPool{};

    // Scratch memory: the world boxes of the moved entities, in the order of TransformChanges.
    std::vector<Box> _bounds{};
};
