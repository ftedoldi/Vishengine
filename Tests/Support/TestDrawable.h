#pragma once

#include "Components/Material.h"
#include "Components/Mesh.h"
#include "Components/Transforms/WorldTransform.h"
#include "Coordinates/Transform.h"

#include <entt/entt.hpp>

/**
 * \brief What an entity needs to be drawn, besides its transform.
 */
struct TestDrawable {
    ::Mesh Mesh{};
    ::Material Material{};

    /**
     * \brief Adds an entity that is drawn this way.
     * \param registry The registry of the scene.
     * \param transform Where the entity is, in the world.
     * \return The entity.
     */
    entt::entity AddInstance(entt::registry& registry, const Transform& transform) const;
};
