#pragma once

#include <entt/entt.hpp>

/**
 * \brief Shows the components that are registered with VE::Reflection, whose types the editor does not know. See
 *  Docs/Reflection.md.
 */
namespace VE::Inspector {

/**
 * \brief Adds a field of a component to a table of properties, as its FieldInfo says. A field that is only computed, or
 *  of a type that a scene could not save, cannot be changed.
 * \param field The field.
 * \param component The component that has the field. It gets what the user chooses.
 * \param registry The registry of the scene, for the names of the entities that a field refers to.
 * \return Whether the user changed it.
 */
bool DrawField(entt::meta_data field, entt::meta_any& component, const entt::registry& registry);

/**
 * \brief Draws a section for each registered component of an entity that is not hidden in the inspector. One that the
 *  user changes is replaced, one that they take away is removed, with the operations of its type.
 * \param registry The registry of the entity.
 * \param entity The entity.
 */
void DrawComponents(entt::registry& registry, entt::entity entity);

/**
 * \brief Draws, in a menu that is open, an item for each registered component that the entity can have and that is not
 *  hidden in the inspector, and adds the one that the user chooses.
 * \param registry The registry of the entity.
 * \param entity The entity.
 * \return Whether there is at least one item.
 */
bool DrawAddMenuItems(entt::registry& registry, entt::entity entity);

}
