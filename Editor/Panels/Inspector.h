#pragma once

#include <entt/entt.hpp>

/**
 * \brief Shows the components that are registered with VE::Reflection, whose types the editor does not know. See
 *  Docs/Reflection.md.
 */
namespace VE::Inspector {

/**
 * \brief Adds a field of a component to a table of properties, as its FieldInfo says. A field of a type that has no
 *  widget cannot be changed.
 * \param field The field.
 * \param component The component that has the field. It gets what the user chooses.
 * \return Whether the user changed it.
 */
bool DrawField(entt::meta_data field, entt::meta_any& component);

/**
 * \brief Draws a section for each registered component of an entity, with its fields and its actions. A component that
 *  the user changes is replaced, and one that they remove is removed: who listens to it is told.
 * \param registry The registry of the entity.
 * \param entity The entity.
 */
void DrawComponents(entt::registry& registry, entt::entity entity);

}
