#pragma once

#include <entt/entt.hpp>

#include <concepts>
#include <cstdint>

/**
 * @brief Runtime descriptions of the components, for code that works with components whose types it does not know.
 *
 * The engine and the game register their own components at startup. See Docs/Reflection.md.
 */
namespace VE::Reflection {

/** @brief Identifier of the function that replaces a registered component. */
inline constexpr entt::id_type ReplaceId{entt::hashed_string::value("Replace")};

/** @brief Identifier of the function that removes a registered component. */
inline constexpr entt::id_type RemoveId{entt::hashed_string::value("Remove")};

/**
 * @brief How the editor shows a field of a registered component, and the values it lets the user give it.
 *
 * Attached to a field with custom<FieldInfo>() right after the field is registered. The texts must be string literals.
 */
struct FieldInfo {
    /** @brief Shown instead of the name of the field. Null: the name. */
    const char* Label{};
    /** @brief What the field is for, shown when the pointer rests on it. Null: nothing. */
    const char* Tooltip{};
    /** @brief How much the value changes for each pixel the mouse drags it. */
    float Speed{0.05f};
    /** @brief Smallest value the user can give. Min and Max both 0: no limits. Not negative for an unsigned field. */
    float Min{};
    /** @brief Largest value the user can give. */
    float Max{};
    /** @brief printf format of a floating point value, with its unit: "%.3f kg". */
    const char* Format{"%.3f"};
    /** @brief Letters of the axes along which the two coordinates of a glm::vec2 or glm::uvec2 lie, as "XZ". */
    const char* Axes{"XY"};
    /** @brief Title of the group the field is shown in, below the fields without one. Null: no group. The fields of a
     *  group are registered one after the other. */
    const char* Group{};
};

/** @brief What a component is for, which the editor shows with an icon and a color. */
enum class ComponentCategory : uint8_t {
    General,
    Physics,
};

/**
 * @brief How the editor shows a registered component.
 *
 * Attached to the type with custom<ComponentInfo>() on the factory returned by RegisterComponent, before any field. The
 * texts must be string literals.
 */
struct ComponentInfo {
    /** @brief Shown instead of the name of the type. Null: the name. */
    const char* Label{};
    /** @brief What the component is for. */
    ComponentCategory Category{ComponentCategory::General};
};

/**
 * @brief An action that the editor offers on a registered component, as a button.
 *
 * Attached with custom<ActionInfo>() right after a function registered with func<>(), whose only parameter is a reference
 * to the component. The component is replaced after the action, also if the action did not change it. The texts must be
 * string literals.
 */
struct ActionInfo {
    /** @brief Text of the button. */
    const char* Label{};
    /** @brief What the action does, shown when the pointer rests on the button. Null: nothing. */
    const char* Tooltip{};
};

/**
 * @brief Replaces the component of an entity. The listeners of on_update<T> are notified.
 * @tparam T Type of the component. Must be copyable.
 * @param registry Registry of the entity.
 * @param entity Entity that has a T.
 * @param component New value of the component.
 */
template<std::copyable T>
void ReplaceComponent(entt::registry& registry, entt::entity entity, const T& component);

/**
 * @brief Removes the component of an entity. The listeners of on_destroy<T> are notified.
 * @tparam T Type of the component.
 * @param registry Registry of the entity.
 * @param entity Entity that has a T.
 */
template<std::movable T>
void RemoveComponent(entt::registry& registry, entt::entity entity);

/**
 * @brief Registers a component type, so that it can be found by name, inspected, replaced and removed.
 * @tparam T Type of the component. Must be copyable.
 * @param name Name of the type. Must be a string literal.
 * @return Factory to which the fields of the component are added, with names that are string literals.
 */
template<std::copyable T>
entt::meta_factory<T> RegisterComponent(const char* name);

/**
 * @brief Replaces the component of an entity with a value whose type is known only at runtime.
 *
 * The listeners of on_update of that type are notified.
 * @param registry Registry of the entity.
 * @param entity Entity that has a component of the same type as component.
 * @param component New value of the component.
 * @return False if the type of component was not registered with RegisterComponent.
 */
bool Replace(entt::registry& registry, entt::entity entity, const entt::meta_any& component);

/**
 * @brief Removes the component of an entity whose type is known only at runtime.
 *
 * The listeners of on_destroy of that type are notified.
 * @param registry Registry of the entity.
 * @param entity Entity that has a component of that type.
 * @param type Type of the component.
 * @return False if the type was not registered with RegisterComponent.
 */
bool Remove(entt::registry& registry, entt::entity entity, entt::meta_type type);

template<std::copyable T>
void ReplaceComponent(entt::registry& registry, const entt::entity entity, const T& component) {
    registry.replace<T>(entity, component);
}

template<std::movable T>
void RemoveComponent(entt::registry& registry, const entt::entity entity) {
    registry.remove<T>(entity);
}

template<std::copyable T>
entt::meta_factory<T> RegisterComponent(const char* const name) {
    entt::meta_factory<T>{}.type(name).template func<&ReplaceComponent<T>>(ReplaceId).template func<&RemoveComponent<T>>(RemoveId);
    // A new factory, so that what is added belongs to the type and not to the function.
    return entt::meta_factory<T>{};
}

}
