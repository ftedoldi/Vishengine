#pragma once

#include "Core/Physics/DescriptionChanges.h"

#include <entt/entt.hpp>

#include <concepts>
#include <utility>
#include <vector>

/**
 * \brief Remembers the objects that a solver has to let go: the ones that lost their entity or their body, and the ones
 *  whose description changed.
 * \tparam Body The component that says where the particles and the constraints of an entity are.
 */
template<std::copyable Body>
class StaleBodies {
public:
    /**
     * \brief Begins to follow the bodies and the descriptions.
     * \param registry The registry of the scene. It outlives this.
     */
    explicit StaleBodies(entt::registry& registry);

    ~StaleBodies();

    StaleBodies(const StaleBodies&) = delete("connected to the signals of the registry by its address");

    StaleBodies& operator=(const StaleBodies&) = delete("connected to the signals of the registry by its address");

    StaleBodies(StaleBodies&&) = delete("connected to the signals of the registry by its address");

    StaleBodies& operator=(StaleBodies&&) = delete("connected to the signals of the registry by its address");

    /**
     * \brief Gives the objects to let go since the last call, and forgets them. An entity whose description changed loses
     *  its body: it is as one that never had it.
     * \return Where the particles and the constraints of the objects are in the solver.
     */
    [[nodiscard]] std::vector<Body> Take();

private:
    void _onDestroyed(entt::registry& registry, entt::entity entity);

    entt::registry& _registry;

    DescriptionChanges _changes;

    std::vector<Body> _bodies{};
};

template<std::copyable Body>
StaleBodies<Body>::StaleBodies(entt::registry& registry) : _registry{registry}, _changes{registry} {
    _registry.on_destroy<Body>().template connect<&StaleBodies::_onDestroyed>(this);
}

template<std::copyable Body>
StaleBodies<Body>::~StaleBodies() {
    _registry.on_destroy<Body>().disconnect(this);
}

template<std::copyable Body>
std::vector<Body> StaleBodies<Body>::Take() {
    for (const auto entity : _changes.Take()) {
        if (_registry.valid(entity)) {
            // _onDestroyed() hears of it.
            _registry.remove<Body>(entity);
        }
    }
    return std::exchange(_bodies, {});
}

template<std::copyable Body>
void StaleBodies<Body>::_onDestroyed(entt::registry& registry, const entt::entity entity) {
    _bodies.push_back(registry.get<const Body>(entity));
}
