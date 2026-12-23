#pragma once

#include "Core/Reflection/Annotations.h"

/**
 * \brief A plane that the particles cannot go through, e.g. a floor. It goes through the position of its entity and
 *  follows it, and the particles stay on the side of its Y.
 */
struct VE_COMPONENT(.Category = VE::Reflection::ComponentCategory::Physics,
                    .Description = "Through its entity: the particles stay on the side of its Y axis.") PlaneCollider {};
