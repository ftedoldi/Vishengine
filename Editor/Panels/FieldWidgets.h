#pragma once

#include <entt/entt.hpp>

/**
 * \brief Shows the fields of the types that are registered with VE::Reflection, whose types the editor does not know.
 *  See Docs/Reflection.md.
 */
namespace VE::Inspector {

/**
 * \brief Adds a field of an object to a table of properties, as its FieldInfo says. A field that is only computed, or of
 *  a type that a scene could not save, cannot be changed.
 * \param field The field.
 * \param object The object that has the field, e.g. a component. It gets what the user chooses.
 * \param registry The registry of the scene, for the names of the entities that a field refers to.
 * \return Whether the user changed it.
 */
bool DrawField(entt::meta_data field, entt::meta_any& object, const entt::registry& registry);

/**
 * \brief Draws all the fields of an object: the ones without a group in a table, then a table for each group.
 * \param object The object, of a registered type. It gets what the user chooses. An empty one has no fields.
 * \param registry The registry of the scene, for the names of the entities that a field refers to.
 * \return Whether the user changed one of them.
 */
bool DrawFields(entt::meta_any& object, const entt::registry& registry);

}
