#include "HiddenLayers.h"

#include "Components/MeshNode.h"
#include "Components/RenderingComponents.h"

namespace {

uint32_t HiddenLayersOf(const entt::registry& registry, const entt::entity entity) {
    const auto* const hidden{registry.valid(entity) ? registry.try_get<const HiddenInLayers>(entity) : nullptr};
    return hidden ? static_cast<uint32_t>(hidden->Layers.Bits.to_ulong()) : 0;
}

}

uint32_t VE::Scene::FindHiddenLayers(const entt::registry& registry, const entt::entity entity, const entt::entity leavingOut) {
    const auto* const owner{registry.valid(entity) ? registry.try_get<const MeshOwner>(entity) : nullptr};
    const uint32_t own{entity == leavingOut ? 0 : HiddenLayersOf(registry, entity)};
    return owner && owner->Node != leavingOut ? own | HiddenLayersOf(registry, owner->Node) : own;
}
