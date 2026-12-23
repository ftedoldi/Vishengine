#pragma once

#include <entt/entt.hpp>

/**
 * \brief Shows the components and the settings that are registered with VE::Reflection, whose types the editor does not
 *  know. See Docs/Reflection.md.
 */
namespace VE::Inspector {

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

/**
 * \brief Draws a section for each registered resource of the scene, as the settings of the physics. One that the scene
 *  does not have is shown with its default, and added when the user changes it.
 * \param registry The registry of the scene.
 * \return Whether there is at least one.
 */
bool DrawSettings(entt::registry& registry);

}
