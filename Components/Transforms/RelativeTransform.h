#pragma once

#include "Coordinates/Transform.h"
#include "Core/Reflection/Annotations.h"

// Shown by the editor in its own section, which edits the rotation in degrees.
struct VE_COMPONENT(.IsHiddenInInspector = true) RelativeTransform {
    Transform Value{};
};