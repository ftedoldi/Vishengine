#pragma once

namespace VE::Reflection {

/**
 * \brief Registers Transform, by its fields, and the components that give an entity its place: RelativeTransform and
 *  Relationship. The two are added and changed as TransformUtils does, and cannot be removed.
 */
void RegisterTransform();

}
