#pragma once

#include "Core/Reflection/Annotations.h"

#include <cstdint>
#include <string>

/**
 * \brief Says which node of a model an entity shows, so that a scene file does not need its meshes: ModelLoader makes
 *  them from it. An entity whose meshes were made by code has none.
 */
struct VE_COMPONENT(.IsHiddenInInspector = true) ModelNode {
    /**
     * \brief The file of the model, as Paths::NameAsset() writes it.
     */
    std::string Model{};

    /**
     * \brief The name of the node in the model.
     */
    std::string Node{};

    /**
     * \brief Which of the nodes with that name, in the order of the model: 0 for the first.
     */
    uint32_t Occurrence{};
};
