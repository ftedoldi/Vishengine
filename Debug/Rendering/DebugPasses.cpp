#include "DebugPasses.h"

#include "Debug/Components/DebugView.h"
#include "RenderingComponents/RenderPasses.h"

namespace VE::DebugPasses {

Frustum GetShownCullingFrustum(const entt::registry& registry, const entt::entity targetEntity, const RenderTarget& target) {
    const auto* const debugView{registry.try_get<const DebugView>(targetEntity)};
    const auto viewpoint{debugView && RenderPasses::IsViewpoint(registry, debugView->ShownCullingViewpoint) ? debugView->ShownCullingViewpoint : target.Viewpoint};
    return FrustumUtils::FromMatrix(registry.get<const Projection>(viewpoint).Matrix * registry.get<const ViewTransform>(viewpoint).Value.ToMatrix());
}

}
