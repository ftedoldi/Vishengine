#pragma once

#include "Core/Reflection/Annotations.h"
#include "Core/Reflection/TypeReader.h"

#include <entt/entt.hpp>

#include <concepts>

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
     * \brief The text of the button.
     */
    const char* Label{};

    /**
     * \brief What it does, shown when the cursor is on the button. Null: nothing.
     */
    const char* Tooltip{};
};

/**
 * \brief How a registered component is added, replaced and removed. A component that must be changed in another way has
 *  operations of its own, which can derive from these and hide only the ones that change: see RegisterComponent.
 * \tparam T The type of the component.
 */
template<std::copyable T>
struct ComponentOperations {
    /**
     * \brief Adds a component with the default value of its fields. Who listens to its construction is told.
     * \param registry The registry of the entity.
     * \param entity The entity. It has no T.
     */
    static void Add(entt::registry& registry, entt::entity entity)
        requires std::default_initializable<T>;

    /**
     * \brief Tells whether the component can be added to an entity.
     * \param registry The registry of the entity.
     * \param entity The entity.
     * \return True when the entity has no T.
     */
    [[nodiscard]] static bool CanAdd(const entt::registry& registry, entt::entity entity);

    /**
     * \brief Replaces the component of an entity. Who listens to its changes is told.
     * \param registry The registry of the entity.
     * \param entity The entity. It has a T.
     * \param component What the component becomes.
     */
    static void Replace(entt::registry& registry, entt::entity entity, const T& component);

    /**
     * \brief Removes the component of an entity, if it has one. Who listens to its removal is told.
     * \param registry The registry of the entity.
     * \param entity The entity.
     */
    static void Remove(entt::registry& registry, entt::entity entity);
};

/**
 * \brief Operations that can add and replace a component: static functions with the names and the parameters of the ones
 *  of ComponentOperations. They need no Remove.
 */
template<typename Operations, typename T>
concept ComponentOperationsOf = requires(entt::registry& registry, const entt::registry& constRegistry, entt::entity entity, const T& component) {
    Operations::Add(registry, entity);
    { Operations::CanAdd(constRegistry, entity) } -> std::convertible_to<bool>;
    Operations::Replace(registry, entity, component);
};

/**
 * \brief Operations that can remove the component too, with a Remove as the one of ComponentOperations.
 */
template<typename Operations>
concept RemovingOperations = requires(entt::registry& registry, entt::entity entity) { Operations::Remove(registry, entity); };

/**
 * \brief Registers a type by its public fields, each with its name and its VE_FIELD, so that a component that has a field
 *  of this type can be described. The enums of the fields are registered with the names of their values.
 * \tparam T The type.
 * \return What more is added to.
 */
template<std::copyable T>
entt::meta_factory<T> RegisterFields();

/**
 * \brief Registers a type of component, with its VE_COMPONENT and its fields as RegisterFields does, so that it can be
 *  found by name, shown, added, replaced and removed.
 * \tparam T The type of the component.
 * \tparam Operations What adds, replaces and removes the component. One whose operations have no Remove cannot be removed.
 * \return What more is added to, as a field computed from the others, with names that are string literals.
 */
template<std::copyable T, ComponentOperationsOf<T> Operations = ComponentOperations<T>>
entt::meta_factory<T> RegisterComponent();

/**
 * \brief How a registered resource of the scene is found and changed, in the context of the registry.
 * \tparam T The type of the resource.
 */
template<std::copyable T>
struct SettingsOperations {
    /**
     * \brief Finds the resource.
     * \param registry The registry of the scene.
     * \return The resource, null when the scene has none.
     */
    [[nodiscard]] static const T* Find(const entt::registry& registry);

    /**
     * \brief Changes the resource, which stays where it is in memory. A scene that has none gets it.
     * \param registry The registry of the scene.
     * \param settings What the resource becomes.
     */
    static void Change(entt::registry& registry, const T& settings);
};

/**
 * \brief Registers a resource that is decided by who makes the scene, as the gravity, so that it is saved with it. Its
 *  fields are described as RegisterFields does.
 * \tparam T The type of the resource.
 * \return What more is added to.
 */
template<std::copyable T>
    requires std::default_initializable<T>
entt::meta_factory<T> RegisterSettings();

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

}

template<std::copyable T>
void VE::Reflection::ComponentOperations<T>::Add(entt::registry& registry, const entt::entity entity)
    requires std::default_initializable<T>
{
    registry.emplace<T>(entity);
}

template<std::copyable T>
bool VE::Reflection::ComponentOperations<T>::CanAdd(const entt::registry& registry, const entt::entity entity) {
    return !registry.all_of<T>(entity);
}

template<std::copyable T>
void VE::Reflection::ComponentOperations<T>::Replace(entt::registry& registry, const entt::entity entity, const T& component) {
    registry.replace<T>(entity, component);
}

template<std::copyable T>
void VE::Reflection::ComponentOperations<T>::Remove(entt::registry& registry, const entt::entity entity) {
    registry.remove<T>(entity);
}

template<std::copyable T>
const T* VE::Reflection::SettingsOperations<T>::Find(const entt::registry& registry) {
    return registry.ctx().template find<const T>();
}

template<std::copyable T>
void VE::Reflection::SettingsOperations<T>::Change(entt::registry& registry, const T& settings) {
    if (auto* const found{registry.ctx().template find<T>()}) {
        *found = settings;
    } else {
        registry.ctx().template emplace<T>(settings);
    }
}

#if defined(__cpp_impl_reflection)

template<std::copyable T>
entt::meta_factory<T> VE::Reflection::RegisterFields() {
    entt::meta_factory<T> factory{};
    factory.type(TypeReader::NameOf<T>());
    TypeReader::DescribeFields(factory);
    return entt::meta_factory<T>{};
}

template<std::copyable T, VE::Reflection::ComponentOperationsOf<T> Operations>
entt::meta_factory<T> VE::Reflection::RegisterComponent() {
    constexpr ComponentInfo info{TypeReader::ReadComponentInfo(^^T)};
    entt::meta_factory<T> factory{};
    factory.type(TypeReader::NameOf<T>())
        .template custom<ComponentInfo>(info)
        .template func<&Operations::Add>(AddId)
        .template func<&Operations::CanAdd>(CanAddId)
        .template func<&Operations::Replace>(ReplaceId);
    if constexpr (RemovingOperations<Operations>) {
        factory.template func<&Operations::Remove>(RemoveId);
    }
    TypeReader::DescribeFields(factory);
    // A new factory, so that what is added belongs to the type and not to the last field.
    return entt::meta_factory<T>{};
}

template<std::copyable T>
    requires std::default_initializable<T>
entt::meta_factory<T> VE::Reflection::RegisterSettings() {
    return RegisterFields<T>()
        .template func<&SettingsOperations<T>::Find>(FindSettingsId)
        .template func<&SettingsOperations<T>::Change>(ChangeSettingsId);
}

#endif
