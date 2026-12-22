#pragma once

#include <entt/entt.hpp>

#include <concepts>
#include <cstdint>

/**
 * \brief Describes the components at run time, for the code that works with components whose types it does not know.
 *  See Docs/Reflection.md.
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
 * \brief How the editor shows a field of a registered component, and which values it accepts. It is attached to the
 *  field, right after the field is registered. The texts are string literals.
 */
struct FieldInfo {
    /**
     * \brief Shown instead of the name of the field. Null: the name.
     */
    const char* Label{};

    /**
     * \brief What the field is for, shown when the cursor is on it. Null: nothing.
     */
    const char* Tooltip{};

    /**
     * \brief How much the value changes for each pixel that the mouse is dragged.
     */
    float Speed{0.05f};

    /**
     * \brief The smallest value that can be chosen, not negative for an unsigned field. There are no limits when this
     *  and Max are 0.
     */
    float Min{};

    /**
     * \brief The largest value that can be chosen.
     */
    float Max{};

    /**
     * \brief How a number is written, as for printf, with its unit: "%.3f kg".
     */
    const char* Format{"%.3f"};

    /**
     * \brief The letters of the axes that two numbers lie along, as "XZ".
     */
    const char* Axes{"XY"};

    /**
     * \brief The title of the group of the field, shown below the fields without one. Null: no group. The fields of a
     *  group are registered one after the other.
     */
    const char* Group{};
};

/**
 * \brief What a component is for, which the editor shows with an icon and a color.
 */
enum class ComponentCategory : uint8_t {
    General,
    Physics,
};

/**
 * \brief How the editor shows a registered component. It is attached to the type before any field. The texts are string
 *  literals.
 */
struct ComponentInfo {
    /**
     * \brief Shown instead of the name of the type. Null: the name.
     */
    const char* Label{};

    ComponentCategory Category{ComponentCategory::General};
};

/**
 * \brief Something that the editor can do to a registered component, as a button. It is attached to a function that
 *  takes only a reference to the component, right after the function is registered. The texts are string literals.
 */
struct ActionInfo {
    /**
     * \brief The text of the button.
     */
    const char* Label{};

    /**
     * \brief What it does, shown when the cursor is on the button. Null: nothing.
     */
    const char* Tooltip{};
};

/**
 * \brief Replaces the component of an entity. Who listens to its changes is told.
 * \tparam T The type of the component.
 * \param registry The registry of the entity.
 * \param entity The entity. It has a T.
 * \param component What the component becomes.
 */
template<std::copyable T>
void ReplaceComponent(entt::registry& registry, entt::entity entity, const T& component);

/**
 * \brief Removes the component of an entity, if it has one. Who listens to its removal is told.
 * \tparam T The type of the component.
 * \param registry The registry of the entity.
 * \param entity The entity.
 */
template<std::movable T>
void RemoveComponent(entt::registry& registry, entt::entity entity);

/**
 * \brief Registers a type of component, so that it can be found by name, shown, replaced and removed.
 * \tparam T The type of the component.
 * \param name The name of the type, a string literal.
 * \return What the fields of the component are added to, with names that are string literals.
 */
template<std::copyable T>
entt::meta_factory<T> RegisterComponent(const char* name);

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
 * \return False when the type is not registered: nothing changes.
 */
bool Remove(entt::registry& registry, entt::entity entity, entt::meta_type type);

}

template<std::copyable T>
void VE::Reflection::ReplaceComponent(entt::registry& registry, const entt::entity entity, const T& component) {
    registry.replace<T>(entity, component);
}

template<std::movable T>
void VE::Reflection::RemoveComponent(entt::registry& registry, const entt::entity entity) {
    registry.remove<T>(entity);
}

template<std::copyable T>
entt::meta_factory<T> VE::Reflection::RegisterComponent(const char* const name) {
    entt::meta_factory<T>{}.type(name).template func<&ReplaceComponent<T>>(ReplaceId).template func<&RemoveComponent<T>>(RemoveId);
    // A new factory, so that what is added belongs to the type and not to the function.
    return entt::meta_factory<T>{};
}
