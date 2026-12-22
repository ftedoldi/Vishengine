#pragma once

#include <entt/entt.hpp>

#include <cstddef>
#include <vector>

/**
 * \brief Counts, in a store, the components that refer to its assets. The handle of a component that exists must be
 *  changed with registry.replace() or registry.patch().
 * \tparam Component The type of the components, which have a handle in Value.
 * \tparam Store The type of the store, which has AddReference() and Release().
 */
template<typename Component, typename Store>
class ComponentReferences {
public:
    /**
     * \brief Counts the components that are there, and from now on follows the registry.
     * \param registry The registry of the scene. It outlives this object.
     * \param store The store of the assets. It outlives this object.
     */
    ComponentReferences(entt::registry& registry, Store& store);

    ~ComponentReferences();

    ComponentReferences(const ComponentReferences&) = delete;

    ComponentReferences& operator=(const ComponentReferences&) = delete;

    ComponentReferences(ComponentReferences&&) = delete;

    ComponentReferences& operator=(ComponentReferences&&) = delete;

private:
    using HandleType = decltype(Component::Value);

    [[nodiscard]] HandleType& _handleOf(entt::entity entity);

    void _onConstruct(entt::registry& registry, entt::entity entity);

    void _onUpdate(entt::registry& registry, entt::entity entity);

    void _onDestroy(entt::registry&, entt::entity entity);

    entt::registry& _registry;

    Store& _store;

    // The handles that were counted, by entity index.
    std::vector<HandleType> _handles{};
};

template<typename Component, typename Store>
ComponentReferences<Component, Store>::ComponentReferences(entt::registry& registry, Store& store) : _registry{registry}, _store{store} {
    for (const auto entity : _registry.view<const Component>()) {
        _onConstruct(_registry, entity);
    }
    _registry.on_construct<Component>().template connect<&ComponentReferences::_onConstruct>(this);
    _registry.on_update<Component>().template connect<&ComponentReferences::_onUpdate>(this);
    _registry.on_destroy<Component>().template connect<&ComponentReferences::_onDestroy>(this);
}

template<typename Component, typename Store>
ComponentReferences<Component, Store>::~ComponentReferences() {
    _registry.on_construct<Component>().disconnect(this);
    _registry.on_update<Component>().disconnect(this);
    _registry.on_destroy<Component>().disconnect(this);
}

template<typename Component, typename Store>
ComponentReferences<Component, Store>::HandleType& ComponentReferences<Component, Store>::_handleOf(const entt::entity entity) {
    const auto index{static_cast<std::size_t>(entt::to_entity(entity))};
    if (index >= _handles.size()) {
        _handles.resize(index + 1);
    }
    return _handles[index];
}

#pragma region Registry signals

template<typename Component, typename Store>
void ComponentReferences<Component, Store>::_onConstruct(entt::registry& registry, const entt::entity entity) {
    _handleOf(entity) = registry.get<const Component>(entity).Value;
    _store.AddReference(_handleOf(entity));
}

template<typename Component, typename Store>
void ComponentReferences<Component, Store>::_onUpdate(entt::registry& registry, const entt::entity entity) {
    const auto oldHandle{_handleOf(entity)};
    // First the new one: they may be the same.
    _onConstruct(registry, entity);
    _store.Release(oldHandle);
}

template<typename Component, typename Store>
void ComponentReferences<Component, Store>::_onDestroy(entt::registry&, const entt::entity entity) {
    // Not the one in the component: it is released only if it was counted.
    _store.Release(_handleOf(entity));
    _handleOf(entity) = {};
}

#pragma endregion
