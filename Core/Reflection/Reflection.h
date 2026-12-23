#pragma once

#include "Core/Reflection/Annotations.h"

#include <entt/entt.hpp>

#include <vector>

/**
 * \brief The registered types at run time, for the code that works with components whose types it does not know. How they
 *  are registered is in Registration.h. See Docs/Reflection.md.
 */
namespace VE::Reflection {

/**
 * \brief The identifier of the function that replaces a registered component.
 */
inline constexpr entt::id_type ReplaceId{entt::hashed_string::value("Replace")};

/**
 * \brief The identifier of the function that removes a registered component.
 */
inline constexpr entt::id_type RemoveId{entt::hashed_string::value("Remove")};

/**
 * \brief The identifier of the function that adds a registered component.
 */
inline constexpr entt::id_type AddId{entt::hashed_string::value("Add")};

/**
 * \brief The identifier of the function that tells whether a registered component can be added.
 */
inline constexpr entt::id_type CanAddId{entt::hashed_string::value("CanAdd")};

/**
 * \brief The identifier of the function that finds a registered resource of the scene.
 */
inline constexpr entt::id_type FindSettingsId{entt::hashed_string::value("FindSettings")};

/**
 * \brief The identifier of the function that changes a registered resource of the scene.
 */
inline constexpr entt::id_type ChangeSettingsId{entt::hashed_string::value("ChangeSettings")};

/**
 * \brief Something that the editor can do to a registered component, as a button. It is attached to a function that
 *  takes only a reference to the component, right after the function is registered. The texts are string literals.
 */
struct ActionInfo {
    /**
     * \brief The text of the button. Never null.
     */
    const char* Label{};

    /**
     * \brief What it does, shown when the cursor is on the button. Null: nothing.
     */
    const char* Tooltip{};
};

/**
 * \brief Gives what the editor needs to know of a field.
 * \param field The field of a registered type.
 * \return What was registered with it, or the default. It is valid as long as the type is registered.
 */
[[nodiscard]] const FieldInfo& GetInfo(entt::meta_data field);

/**
 * \brief Gives what the editor needs to know of a type.
 * \param type A registered type.
 * \return What was registered with it, or the default. It is valid as long as the type is registered.
 */
[[nodiscard]] const ComponentInfo& GetInfo(entt::meta_type type);

/**
 * \brief Tells whether a type is described by its fields. A tag is not, and neither is a type that is not registered.
 * \param type The type.
 * \return Whether it has at least one field.
 */
[[nodiscard]] bool HasFields(entt::meta_type type);

/**
 * \brief Finds the registered types that something can be done with. It goes through all of them.
 * \param function The identifier of the function that does it, as ReplaceId.
 * \return The types that have the function, by name.
 */
[[nodiscard]] std::vector<entt::meta_type> FindTypesWith(entt::id_type function);

/**
 * \brief Replaces the component of an entity with a value whose type is known only at run time. Who listens to its
 *  changes is told.
 * \param registry The registry of the entity.
 * \param entity The entity. It has a component of that type.
 * \param component What the component becomes.
 * \return False when the type is not registered: nothing changes.
 */
bool Replace(entt::registry& registry, entt::entity entity, const entt::meta_any& component);

/**
 * \brief Removes the component of an entity whose type is known only at run time. Who listens to its removal is told.
 * \param registry The registry of the entity.
 * \param entity The entity.
 * \param type The type of the component.
 * \return False when the type is not registered, or cannot be removed: nothing changes.
 */
bool Remove(entt::registry& registry, entt::entity entity, entt::meta_type type);

/**
 * \brief Adds a component whose type is known only at run time to an entity, with what else the entity needs for it.
 * \param registry The registry of the entity.
 * \param entity The entity. CanAdd() says yes for it.
 * \param type The type of the component.
 * \return False when the type is not registered: nothing changes.
 */
bool Add(entt::registry& registry, entt::entity entity, entt::meta_type type);

/**
 * \brief Tells whether a component whose type is known only at run time can be added to an entity.
 * \param registry The registry of the entity.
 * \param entity The entity.
 * \param type The type of the component.
 * \return Whether it can. False when the type is not registered.
 */
[[nodiscard]] bool CanAdd(const entt::registry& registry, entt::entity entity, entt::meta_type type);

/**
 * \brief Finds a resource of the scene whose type is known only at run time.
 * \param registry The registry of the scene.
 * \param type The type of the resource.
 * \return A reference to the resource, which cannot be changed. Empty when the scene has none, or the type is not
 *  registered as settings.
 */
[[nodiscard]] entt::meta_any FindSettings(const entt::registry& registry, entt::meta_type type);

/**
 * \brief Changes a resource of the scene whose type is known only at run time. A scene that has none gets it.
 * \param registry The registry of the scene.
 * \param settings What the resource becomes.
 * \return False when the type is not registered as settings: nothing changes.
 */
bool ChangeSettings(entt::registry& registry, const entt::meta_any& settings);

}
