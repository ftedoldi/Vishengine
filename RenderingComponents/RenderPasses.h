#pragma once

#include "Components/Projections.h"
#include "Components/RenderingComponents.h"
#include "Components/Transforms/ViewTransform.h"
#include "Coordinates/Transform.h"
#include "DataStructures/Frustum.h"
#include "RenderingComponents/RenderContext.h"

#include <entt/entt.hpp>
#include <glm/glm.hpp>

#include <concepts>

// What the systems that draw a layer have in common.
// They read: RenderTarget, ViewTransform, Projection.
namespace RenderPasses {

// The viewpoint (e.g. a light) may have been deleted, or have lost its components.
[[nodiscard]] inline bool IsViewpoint(const entt::registry& registry, const entt::entity entity) {
    return registry.valid(entity) && registry.all_of<ViewTransform, Projection>(entity);
}

// Binds the framebuffer of every target with the layer, and calls draw(target entity, target, view transform, projection matrix).
template<typename Draw>
    requires std::invocable<const Draw&, entt::entity, const RenderTarget&, const Transform&, const glm::mat4&>
void ForEach(const entt::registry& registry, const RenderContext& context, const RenderLayer layer, const Draw& draw) {
    for (const auto [entity, target] : registry.view<const RenderTarget>().each()) {
        const auto* const framebuffer{context.Framebuffers.Get(target.Output)};
        if (framebuffer && target.Layers.Contains(layer) && IsViewpoint(registry, target.Viewpoint)) {
            framebuffer->BindWithoutClearing();
            draw(entity, target, registry.get<const ViewTransform>(target.Viewpoint).Value, registry.get<const Projection>(target.Viewpoint).Matrix);
        }
    }
}

// What is drawn in a target: the frustum of its culling viewpoint, or of its viewpoint, which must be one (see IsViewpoint).
[[nodiscard]] Frustum GetCullingFrustum(const entt::registry& registry, const RenderTarget& target);

// Culls the scene, on the GPU, for a target, and binds the result for drawing.
void CullAndBind(const entt::registry& registry, RenderContext& context, const RenderTarget& target);

}
