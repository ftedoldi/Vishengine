#pragma once

#include "Core/Reflection/Annotations.h"

#include <string>

/**
 * \brief The name of an entity, for the user. Change it with registry.patch(), so that the editor shows the new one.
 */
struct VE_COMPONENT(.IsHiddenInInspector = true) Name {
    std::string Value{};
};
