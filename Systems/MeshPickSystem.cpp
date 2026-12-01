#include "MeshPickSystem.h"

#include "Components/MeshNode.h"
#include "Components/PickingComponents.h"
#include "Components/RenderingComponents.h"
#include "ScopedTimer.h"

void MeshPickSystem::Update(entt::registry& registry, RenderContext& context) const {
    for (const auto [entity, request] : registry.view<const PickRequest>(entt::exclude<PickResult>).each()) {
        PROFILE_SCOPE("Pick request");
        auto hit{_meshPicker.Pick(context.Scene, context.Scene.AcquireView(), context.Materials, *context.Shaders.GetShader(ShaderID::InstanceCulling),
                                  *context.Shaders.GetShader(ShaderID::Picking), request)};
        if (hit) {
            if (const auto* const owner{registry.try_get<const MeshOwner>(hit->Entity)}; owner && registry.valid(owner->Node)) {
                hit->Entity = owner->Node;
            }
        }
        registry.emplace<PickResult>(entity, hit);
    }
}
