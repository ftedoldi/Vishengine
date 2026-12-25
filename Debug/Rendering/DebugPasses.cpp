#include "DebugPasses.h"

#include "Components/Projections.h"
#include "Components/Transforms/ViewTransform.h"
#include "Debug/Components/DebugView.h"
#include "Rendering/RenderPasses.h"

namespace {

entt::entity FindShownViewpoint(const entt::registry& registry, const entt::entity viewEntity, const View& view) {
    const auto* const debugView{registry.try_get<const DebugView>(viewEntity)};
    return debugView && RenderPasses::IsViewpoint(registry, debugView->ShownCullingViewpoint) ? debugView->ShownCullingViewpoint : view.Viewpoint;
}

}

Frustum VE::DebugPasses::GetShownCullingFrustum(const entt::registry& registry, const entt::entity viewEntity, const View& view) {
    const auto viewpoint{FindShownViewpoint(registry, viewEntity, view)};
    return FrustumUtils::FromMatrix(registry.get<const Projection>(viewpoint).Matrix * registry.get<const ViewTransform>(viewpoint).Value.ToMatrix());
}

const View* VE::DebugPasses::FindShownView(const entt::registry& registry, const entt::entity viewEntity, const View& view) {
    const auto viewpoint{FindShownViewpoint(registry, viewEntity, view)};
    for (const auto [entity, shown] : registry.view<const View>().each()) {
        if (shown.Viewpoint == viewpoint && shown.Layers.Contains(RenderLayer::SceneMeshes)) {
            return &shown;
        }
    }
    return nullptr;
}
