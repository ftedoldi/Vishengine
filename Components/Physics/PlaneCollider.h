#pragma once

#include "Core/Reflection/Annotations.h"

// A plane that the particles cannot go through, e.g. a floor: it goes through the position of its entity, and they stay on the side of its
// Y axis. It follows its entity.
struct VE_COMPONENT(.Category = VE::Reflection::ComponentCategory::Physics,
                    .Description = "Through its entity: the particles stay on the side of its Y axis.") PlaneCollider {};
