#pragma once

#include <entt/entt.hpp>

/**
 * @brief Inspector of the components registered with VE::Reflection, whose types the editor does not know.
 *
 * See Docs/Reflection.md.
 */
namespace VE::Inspector {

/**
 * @brief Draws an editable row of a property table for a field of a component.
 *
 * A field with a VE::Reflection::FieldInfo is shown with its label, limits, format, axes and tooltip. A field of an enum is a
 * choice among the values registered for the enum, shown with their names. A field registered with a getter and no setter,
 * and a field of a type without a widget, are shown as read-only.
 * @param field Field to draw.
 * @param component Component that owns the field. Receives the value edited by the user.
 * @return True if the user changed the field.
 */
bool DrawField(entt::meta_data field, entt::meta_any& component);

/**
 * @brief Draws an editable section for each registered component of an entity, except those hidden in the inspector.
 *
 * A section has the label of the VE::Reflection::ComponentInfo of its component, the icon and color of its category, and
 * its description above the fields; the fields of a group are under its title, and each function registered with a
 * VE::Reflection::ActionInfo is a button below them. A component changed by the user, or on which an action was done, is
 * replaced in the registry, and the listeners of its on_update are notified; one the user removes is removed, and those of
 * its on_destroy are.
 * @param registry Registry of the entity.
 * @param entity Entity to inspect.
 */
void DrawComponents(entt::registry& registry, entt::entity entity);

/**
 * @brief Draws a menu item for each registered component that can be added to an entity and is not hidden in the
 * inspector, in the order of their labels, and adds the one the user chooses.
 *
 * To be called inside a popup or a menu.
 * @param registry Registry of the entity.
 * @param entity Entity to which the components would be added.
 * @return True if it drew at least one item.
 */
bool DrawAddMenuItems(entt::registry& registry, entt::entity entity);

}
