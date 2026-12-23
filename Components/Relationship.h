#pragma once

#include "Core/Reflection/Annotations.h"

#include <entt/entt.hpp>

#include <vector>

/**
 * \brief The parent and the children of an entity in the hierarchy of the scene. The mesh entities are not in it: they
 *  belong to their node, see MeshNode. Change it only with TransformUtils, which keeps the two sides in step.
 */
struct VE_COMPONENT(.IsHiddenInInspector = true) Relationship {
    /**
     * \brief The parent of the entity, null when it has none.
     */
    entt::entity Parent{entt::null};

    /**
     * \brief The entities whose parent is this one, in the order that the editor shows them.
     */
    VE_FIELD(.IsDerived = true)
    std::vector<entt::entity> Children{};
};
