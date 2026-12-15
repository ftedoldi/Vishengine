#pragma once

#include <entt/entt.hpp>

#include <concepts>

/**
 * @brief Runtime descriptions of the components, for code that works with components whose types it does not know.
 *
 * The engine and the game register their own components at startup. See Docs/Reflection.md.
 */
namespace VE::Reflection {

/** @brief Identifier of the function that replaces a registered component. */
inline constexpr entt::id_type ReplaceId{entt::hashed_string::value("Replace")};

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
 * @brief Registers a component type, so that it can be found by name, inspected and replaced.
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

template<std::copyable T>
void ReplaceComponent(entt::registry& registry, const entt::entity entity, const T& component) {
    registry.replace<T>(entity, component);
}

template<std::copyable T>
entt::meta_factory<T> RegisterComponent(const char* const name) {
    entt::meta_factory<T>{}.type(name).template func<&ReplaceComponent<T>>(ReplaceId);
    // A new factory, so that what is added belongs to the type and not to the function.
    return entt::meta_factory<T>{};
}

}
