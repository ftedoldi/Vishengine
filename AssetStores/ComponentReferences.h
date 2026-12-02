#pragma once

#include <entt/entt.hpp>

#include <cstddef>
#include <vector>

// Counts, in a store, the components that refer to its assets: Component has a handle in Value, and Store has AddReference() and
// Release(). Based on the registry signals: the handle of an existing component must be changed with registry.replace() or patch().
template<typename Component, typename Store>
class ComponentReferences {
public:
    ComponentReferences(entt::registry& registry, Store& store) : _registry{registry}, _store{store} {
        for (const auto entity : _registry.view<const Component>()) {
            _onConstruct(_registry, entity);
        }
        _registry.on_construct<Component>().template connect<&ComponentReferences::_onConstruct>(this);
        _registry.on_update<Component>().template connect<&ComponentReferences::_onUpdate>(this);
        _registry.on_destroy<Component>().template connect<&ComponentReferences::_onDestroy>(this);
    }

    ~ComponentReferences() {
        _registry.on_construct<Component>().disconnect(this);
        _registry.on_update<Component>().disconnect(this);
        _registry.on_destroy<Component>().disconnect(this);
    }

    ComponentReferences(const ComponentReferences&) = delete;
    ComponentReferences& operator=(const ComponentReferences&) = delete;
    ComponentReferences(ComponentReferences&&) = delete;
    ComponentReferences& operator=(ComponentReferences&&) = delete;

private:
    using HandleType = decltype(Component::Value);

    [[nodiscard]] HandleType& _handleOf(const entt::entity entity) {
        const auto index{static_cast<std::size_t>(entt::to_entity(entity))};
        if (index >= _handles.size()) {
            _handles.resize(index + 1);
        }
        return _handles[index];
    }

    void _onConstruct(entt::registry& registry, const entt::entity entity) {
        _handleOf(entity) = registry.get<const Component>(entity).Value;
        _store.AddReference(_handleOf(entity));
    }

    void _onUpdate(entt::registry& registry, const entt::entity entity) {
        const auto oldHandle{_handleOf(entity)};
        // First the new one: they may be the same.
        _onConstruct(registry, entity);
        _store.Release(oldHandle);
    }

    void _onDestroy(entt::registry&, const entt::entity entity) {
        // Not the one in the component: it is released only if it was counted.
        _store.Release(_handleOf(entity));
        _handleOf(entity) = {};
    }

    entt::registry& _registry;

    Store& _store;

    // The handles that were counted, by entity index.
    std::vector<HandleType> _handles{};
};
