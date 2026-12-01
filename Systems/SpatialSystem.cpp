#include "SpatialSystem.h"

#include "Components/BoundingBox.h"
#include "Components/OctreeLocation.h"
#include "Components/Transforms/WorldTransform.h"
#include "DataStructures/Octree.h"

#include <cassert>

SpatialSystem::SpatialSystem(Octree* const octree, entt::registry& registry, entt::dispatcher& sceneDispatcher)
    : _octree{octree}, _registry{registry}, _dispatcher{sceneDispatcher} {
    _dispatcher.sink<GameEvents::TransformsUpdated>().connect<&SpatialSystem::_onTransformsUpdated>(this);
    _registry.on_construct<BoundingBox>().connect<&SpatialSystem::_onComponentConstructed>(this);
    _registry.on_construct<WorldTransform>().connect<&SpatialSystem::_onComponentConstructed>(this);
    _registry.on_destroy<OctreeLocation>().connect<&SpatialSystem::_onOctreeLocationDestroyed>(this);
}

SpatialSystem::~SpatialSystem() {
    _dispatcher.sink<GameEvents::TransformsUpdated>().disconnect(this);
    _registry.on_construct<BoundingBox>().disconnect(this);
    _registry.on_construct<WorldTransform>().disconnect(this);
    _registry.on_destroy<OctreeLocation>().disconnect(this);
}

void SpatialSystem::_onComponentConstructed(entt::registry& registry, const entt::entity entity) {
    if (registry.all_of<BoundingBox, WorldTransform>(entity)) {
        _newEntities.push_back(entity);
    }
}

void SpatialSystem::_onOctreeLocationDestroyed(entt::registry& registry, const entt::entity entity) const {
    _octree->Remove(entity, registry);
}

void SpatialSystem::_onTransformsUpdated(const GameEvents::TransformsUpdated& transformsUpdatedEvent) {
    _movedEntities.insert(_movedEntities.end(), transformsUpdatedEvent.Entities.begin(), transformsUpdatedEvent.Entities.end());
}

void SpatialSystem::Init() const {
    assert(_octree);
    // The smallest cells are about 1/1000 of the scene.
    constexpr int32_t maxDepth{10};
    _octree->Init(_registry, maxDepth);
}

void SpatialSystem::Update(entt::registry& registry) {
    assert(_octree);
    if (!_octree->GetRootNode()) {
        return;
    }

    // The entities may have been destroyed, or have lost their components, in the meantime.
    for (const auto entity : _newEntities) {
        if (registry.valid(entity) && registry.all_of<BoundingBox, WorldTransform>(entity) && !registry.all_of<OctreeLocation>(entity)) {
            _octree->Insert(entity, registry);
        }
    }
    _newEntities.clear();

    _octree->Update(_movedEntities, registry);
    _movedEntities.clear();
}
