#pragma once

#include "Core/Reflection/Annotations.h"

#include <entt/entt.hpp>

#include <algorithm>
#include <concepts>
#include <cstdint>
#include <ranges>
#include <string>
#include <string_view>
#include <type_traits>

#if defined(__cpp_impl_reflection)
#include <meta>
#endif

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

/** @brief Identifier of the function that adds a registered component. */
inline constexpr entt::id_type AddId{entt::hashed_string::value("Add")};

/** @brief Identifier of the function that tells whether a registered component can be added to an entity. */
inline constexpr entt::id_type CanAddId{entt::hashed_string::value("CanAdd")};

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
 * @brief The operations that add, replace and remove a registered component, through the registry.
 *
 * A component that must be changed in another way is registered with operations of its own, which may derive from these
 * and hide only those that change. See RegisterComponent.
 * @tparam T Type of the component.
 */
template<std::copyable T>
struct ComponentOperations {
    /**
     * @brief Adds to an entity a T with the values of its default initializers. The listeners of on_construct<T> are
     * notified.
     * @param registry Registry of the entity.
     * @param entity Entity without a T.
     */
    static void Add(entt::registry& registry, entt::entity entity)
        requires std::default_initializable<T>;

    /**
     * @brief Tells whether a T can be added to an entity.
     * @param registry Registry of the entity.
     * @param entity Entity to which the T would be added.
     * @return True if the entity has no T.
     */
    [[nodiscard]] static bool CanAdd(const entt::registry& registry, entt::entity entity);

    /**
     * @brief Replaces the T of an entity. The listeners of on_update<T> are notified.
     * @param registry Registry of the entity.
     * @param entity Entity that has a T.
     * @param component New value of the component.
     */
    static void Replace(entt::registry& registry, entt::entity entity, const T& component);

    /**
     * @brief Removes the T of an entity. The listeners of on_destroy<T> are notified.
     * @param registry Registry of the entity.
     * @param entity Entity that has a T.
     */
    static void Remove(entt::registry& registry, entt::entity entity);
};

/**
 * @brief Operations with which a component can be added and replaced: static functions with the names and the parameters
 * of those of ComponentOperations<T>, but Remove.
 */
template<typename Operations, typename T>
concept ComponentOperationsOf = requires(entt::registry& registry, const entt::registry& constRegistry, entt::entity entity, const T& component) {
    Operations::Add(registry, entity);
    { Operations::CanAdd(constRegistry, entity) } -> std::convertible_to<bool>;
    Operations::Replace(registry, entity, component);
};

/** @brief Operations with which a component can also be removed: they have the Remove of ComponentOperations<T>. */
template<typename Operations>
concept RemovingOperations = requires(entt::registry& registry, entt::entity entity) { Operations::Remove(registry, entity); };

/**
 * @brief Registers a type by its public fields, each with its own name and the VE::Reflection::FieldInfo it is annotated
 * with, so that a component whose field has this type can be inspected. The enums of the fields are registered with their
 * enumerators.
 * @tparam T Type of the value. Must be copyable.
 * @return Factory of the type.
 */
template<std::copyable T>
entt::meta_factory<T> RegisterFields();

/**
 * @brief Registers a component type with its name, the VE::Reflection::ComponentInfo it is annotated with and its fields as
 * RegisterFields does, so that it can be found by name, inspected, added, replaced and, if its operations can, removed.
 * @tparam T Type of the component. Must be copyable.
 * @tparam Operations What adds, replaces and removes a T on an entity. A component that must be added with what else the
 * entity needs, or changed only in some way, has operations of its own. A component whose operations have no Remove cannot
 * be removed.
 * @return Factory to which more is added, as a field computed from the others, with a name that is a string literal.
 */
template<std::copyable T, ComponentOperationsOf<T> Operations = ComponentOperations<T>>
entt::meta_factory<T> RegisterComponent();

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
 * @return False if the type was not registered with RegisterComponent, or its operations cannot remove it.
 */
bool Remove(entt::registry& registry, entt::entity entity, entt::meta_type type);

/**
 * @brief Adds to an entity a component whose type is known only at runtime, with the function it was registered with.
 * @param registry Registry of the entity.
 * @param entity Entity to which CanAdd says that a component of that type can be added.
 * @param type Type of the component.
 * @return False if the type was not registered with RegisterComponent.
 */
bool Add(entt::registry& registry, entt::entity entity, entt::meta_type type);

/**
 * @brief Tells whether a component whose type is known only at runtime can be added to an entity.
 * @param registry Registry of the entity.
 * @param entity Entity to which the component would be added.
 * @param type Type of the component.
 * @return The answer of the function the type was registered with. False if the type was not registered with
 * RegisterComponent.
 */
[[nodiscard]] bool CanAdd(const entt::registry& registry, entt::entity entity, entt::meta_type type);

template<std::copyable T>
void ComponentOperations<T>::Add(entt::registry& registry, const entt::entity entity)
    requires std::default_initializable<T>
{
    registry.emplace<T>(entity);
}

template<std::copyable T>
bool ComponentOperations<T>::CanAdd(const entt::registry& registry, const entt::entity entity) {
    return !registry.all_of<T>(entity);
}

template<std::copyable T>
void ComponentOperations<T>::Replace(entt::registry& registry, const entt::entity entity, const T& component) {
    registry.replace<T>(entity, component);
}

template<std::copyable T>
void ComponentOperations<T>::Remove(entt::registry& registry, const entt::entity entity) {
    registry.remove<T>(entity);
}

// What follows reads the types with the reflection of C++26, which the tools that cannot read it yet do not see: to them
// the two functions are only declared.
#if defined(__cpp_impl_reflection)

namespace Detail {

// "HalfSize" as "Half size", or as "Half Size" when each word keeps its capital.
consteval std::string WordsOf(const std::string_view name, const bool areWordsCapitalized) {
    std::string words{};
    for (const auto [index, letter] : std::views::enumerate(name)) {
        const bool startsAWord{index > 0 && letter >= 'A' && letter <= 'Z' && name[index - 1] >= 'a' && name[index - 1] <= 'z'};
        if (startsAWord) {
            words += ' ';
        }
        words += startsAWord && !areWordsCapitalized ? static_cast<char>(letter - 'A' + 'a') : letter;
    }
    return words;
}

// A name too long for the array stops the compilation, which does not write outside an array.
template<std::size_t Size>
consteval void CopyText(char (&text)[Size], const std::string_view value) {
    std::ranges::copy(value, text);
}

// What a declaration is annotated with, or the default.
template<typename Info>
consteval Info AnnotationOf(const std::meta::info annotated) {
    const auto annotations{std::meta::annotations_of_with_type(annotated, ^^Info)};
    return annotations.empty() ? Info{} : std::meta::extract<Info>(annotations.front());
}

consteval FieldInfo FieldInfoOf(const std::meta::info field) {
    FieldInfo info{AnnotationOf<FieldInfo>(field)};
    if (info.Label[0] == '\0') {
        CopyText(info.Label, WordsOf(std::meta::identifier_of(field), false));
    }
    return info;
}

consteval ComponentInfo ComponentInfoOf(const std::meta::info type) {
    ComponentInfo info{AnnotationOf<ComponentInfo>(type)};
    if (info.Label[0] == '\0') {
        CopyText(info.Label, WordsOf(std::meta::identifier_of(type), true));
    }
    return info;
}

template<typename Enum>
    requires std::is_enum_v<Enum>
void RegisterEnumerators() {
    entt::meta_factory<Enum> factory{};
    factory.type(std::define_static_string(std::meta::identifier_of(^^Enum)));
    template for (constexpr std::meta::info enumerator : std::define_static_array(std::meta::enumerators_of(^^Enum))) {
        factory.template data<([:enumerator:])>(std::define_static_string(std::meta::identifier_of(enumerator)));
    }
}

template<typename T>
void RegisterFieldsOf(entt::meta_factory<T>& factory) {
    constexpr auto access{std::meta::access_context::unprivileged()};
    template for (constexpr std::meta::info field : std::define_static_array(std::meta::nonstatic_data_members_of(^^T, access))) {
        constexpr FieldInfo info{FieldInfoOf(field)};
        factory.template data<&[:field:]>(std::define_static_string(std::meta::identifier_of(field))).template custom<FieldInfo>(info);
        using Field = [:std::meta::type_of(field):];
        if constexpr (std::is_enum_v<Field>) {
            RegisterEnumerators<Field>();
        }
    }
}

}

template<std::copyable T>
entt::meta_factory<T> RegisterFields() {
    entt::meta_factory<T> factory{};
    factory.type(std::define_static_string(std::meta::identifier_of(^^T)));
    Detail::RegisterFieldsOf(factory);
    return entt::meta_factory<T>{};
}

template<std::copyable T, ComponentOperationsOf<T> Operations>
entt::meta_factory<T> RegisterComponent() {
    constexpr ComponentInfo info{Detail::ComponentInfoOf(^^T)};
    entt::meta_factory<T> factory{};
    factory.type(std::define_static_string(std::meta::identifier_of(^^T)))
        .template custom<ComponentInfo>(info)
        .template func<&Operations::Add>(AddId)
        .template func<&Operations::CanAdd>(CanAddId)
        .template func<&Operations::Replace>(ReplaceId);
    if constexpr (RemovingOperations<Operations>) {
        factory.template func<&Operations::Remove>(RemoveId);
    }
    Detail::RegisterFieldsOf(factory);
    // A new factory, so that what is added belongs to the type and not to the last field.
    return entt::meta_factory<T>{};
}

#elif !defined(__clang__)
#error "The reflection of C++26 is needed: GCC 16 or newer, with -std=c++26 -freflection"
#endif

}
