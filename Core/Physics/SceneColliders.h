#pragma once

#include "AssetStores/Handle.h"
#include "AssetStores/MeshAsset.h"
#include "AssetStores/MeshStore.h"
#include "Coordinates/Transform.h"
#include "DataStructures/Plane.h"
#include "Physics/Colliders/ColliderSet.h"
#include "Physics/Colliders/Solid.h"
#include "Physics/Colliders/TriangleBvh.h"
#include "Resources/PhysicsColliders.h"

#include <entt/entt.hpp>
#include <glm/vec3.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

/**
 * \brief Whose a collider is. An entity may have a collider of each kind.
 */
struct ColliderOwner {
    entt::entity Entity{entt::null};

    /**
     * \brief The place of the kind in SolidShape, 0 for a plane.
     */
    std::size_t Kind{};

    /**
     * \brief Which mesh of the entity, for a MeshCollider.
     */
    uint32_t Part{};

    [[nodiscard]] bool operator==(const ColliderOwner&) const = default;
};

/**
 * \brief The colliders of one type that the scene has, in the order of their owners.
 * \tparam Collider A Plane or a Solid.
 */
template<typename Collider>
struct GatheredColliders {
    std::vector<Collider> Starts{};

    std::vector<Collider> Targets{};

    std::vector<ColliderOwner> Owners{};

    /**
     * \brief The owners that the scene had the last time.
     */
    std::vector<ColliderOwner> OwnersBefore{};
};

/**
 * \brief Finds the colliders of the entities, as a solver takes them.
 */
class SceneColliders {
public:
    /**
     * \brief Makes it without colliders.
     * \param meshes The store of the meshes, for the mesh colliders, which stop nothing when it is null. It outlives
     *  this.
     */
    explicit SceneColliders(const MeshStore* meshes);

    /**
     * \brief Finds the colliders that the scene has now. A mesh that collides for the first time is read from the GPU,
     *  which waits for it.
     * \param registry The registry of the scene.
     * \param origin Where the origin of the solver is, in the world.
     * \param now Where the solver has the colliders that the last call found, in its space.
     * \return Where each collider begins, and where its entity is, in the space of the solver. Valid until the next
     *  call, and the triangles of the meshes as long as this lives.
     */
    [[nodiscard]] PhysicsColliders Gather(const entt::registry& registry, glm::vec3 origin, const ColliderSet& now);

private:
    struct MeshShape {
        Handle<MeshAsset> Mesh{};
        std::unique_ptr<TriangleBvh> Triangles{};
    };

    void _gatherPlanes(const entt::registry& registry, glm::vec3 origin);

    void _gatherSolids(const entt::registry& registry, glm::vec3 origin);

    void _addSolid(const ColliderOwner& owner, const SolidShape& shape, const Transform& world, glm::vec3 origin);

    // Null when the mesh is not there.
    [[nodiscard]] const TriangleBvh* _findShape(Handle<MeshAsset> mesh);

    const MeshStore* _meshes{};

    // Never removed: the solvers keep their addresses.
    std::vector<MeshShape> _shapes{};

    GatheredColliders<Plane> _planes{};

    GatheredColliders<Solid> _solids{};
};
