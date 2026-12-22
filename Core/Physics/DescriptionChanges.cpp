#include "DescriptionChanges.h"

#include "Components/Physics/Cloth.h"
#include "Components/Physics/LooseParticles.h"
#include "Components/Physics/PhysicsEffectTag.h"
#include "Components/Physics/Rope.h"

#include <utility>

DescriptionChanges::DescriptionChanges(entt::registry& registry) : _registry{registry} {
    _registry.on_update<Rope>().connect<&DescriptionChanges::_onChanged>(this);
    _registry.on_destroy<Rope>().connect<&DescriptionChanges::_onChanged>(this);
    _registry.on_update<Cloth>().connect<&DescriptionChanges::_onChanged>(this);
    _registry.on_destroy<Cloth>().connect<&DescriptionChanges::_onChanged>(this);
    _registry.on_update<LooseParticles>().connect<&DescriptionChanges::_onChanged>(this);
    _registry.on_destroy<LooseParticles>().connect<&DescriptionChanges::_onChanged>(this);
    _registry.on_construct<PhysicsEffectTag>().connect<&DescriptionChanges::_onChanged>(this);
    _registry.on_destroy<PhysicsEffectTag>().connect<&DescriptionChanges::_onChanged>(this);
}

DescriptionChanges::~DescriptionChanges() {
    _registry.on_update<Rope>().disconnect(this);
    _registry.on_destroy<Rope>().disconnect(this);
    _registry.on_update<Cloth>().disconnect(this);
    _registry.on_destroy<Cloth>().disconnect(this);
    _registry.on_update<LooseParticles>().disconnect(this);
    _registry.on_destroy<LooseParticles>().disconnect(this);
    _registry.on_construct<PhysicsEffectTag>().disconnect(this);
    _registry.on_destroy<PhysicsEffectTag>().disconnect(this);
}

std::vector<entt::entity> DescriptionChanges::Take() {
    return std::exchange(_entities, {});
}

void DescriptionChanges::_onChanged(entt::registry&, const entt::entity entity) {
    _entities.push_back(entity);
}
