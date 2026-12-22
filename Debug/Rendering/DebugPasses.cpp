#include "DebugPasses.h"

#include "Components/Projections.h"
#include "Components/Transforms/ViewTransform.h"
#include "Debug/Components/DebugView.h"
#include "RenderingComponents/RenderPasses.h"

Frustum VE::DebugPasses::GetShownCullingFrustum(const entt::registry& registry, const entt::entity targetEntity, const RenderTarget& target) {
    const auto* const debugView{registry.try_get<const DebugView>(targetEntity)};
    const auto viewpoint{debugView && RenderPasses::IsViewpoint(registry, debugView->ShownCullingViewpoint) ? debugView->ShownCullingViewpoint : target.Viewpoint};
    return FrustumUtils::FromMatrix(registry.get<const Projection>(viewpoint).Matrix * registry.get<const ViewTransform>(viewpoint).Value.ToMatrix());
}
