#pragma once

#include "Core/Reflection/Annotations.h"

#include <string>

// Shown by the editor in the header of the inspector.
struct VE_COMPONENT(.IsHiddenInInspector = true) Name {
    std::string Value{};
};