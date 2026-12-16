#pragma once

namespace VE::Reflection {

/**
 * @brief Registers Transform, by its fields, and RelativeTransform, hidden in the inspector.
 *
 * A RelativeTransform is added and replaced as TransformUtils does it, and cannot be removed.
 */
void RegisterTransform();

}
