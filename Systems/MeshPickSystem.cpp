#include "MeshPickSystem.h"

#include "Components/MeshNode.h"
#include "Resources/MeshPicking.h"
#include "ScopedTimer.h"

#include <utility>

void MeshPickSystem::Update(entt::registry& registry, RenderContext& context) const {
    auto* const picking{registry.ctx().find<MeshPicking>()};
    if (!picking || !picking->Request) {
        return;
    }
    PROFILE_SCOPE("Pick request");
    const auto request{*std::exchange(picking->Request, std::nullopt)};
    auto hit{_meshPicker.Pick(context.Scene, context.Scene.AcquireView(), context.Assets, context.Shaders.Culling, context.Shaders.Picking, request)};
    if (hit) {
        if (const auto* const owner{registry.try_get<const MeshOwner>(hit->Entity)}; owner && registry.valid(owner->Node)) {
            hit->Entity = owner->Node;
        }
    }
    picking->Result = PickResult{hit};
}
