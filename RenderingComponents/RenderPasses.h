#pragma once

#include "Components/Projections.h"
#include "Components/RenderingComponents.h"
#include "Components/Transforms/ViewTransform.h"
#include "Coordinates/Transform.h"
#include "RenderingComponents/RenderContext.h"

#include <entt/entt.hpp>
#include <glm/glm.hpp>

#include <cstddef>

// What the systems that draw a layer have in common.
// They read: RenderTarget, ViewTransform, Projection.
namespace RenderPasses {

// The viewpoint (e.g. a light) may have been deleted, or have lost its components.
[[nodiscard]] inline bool IsViewpoint(const entt::registry& registry, const entt::entity entity) {
    return registry.valid(entity) && registry.all_of<ViewTransform, Projection>(entity);
}

// Binds the framebuffer of every pass that draws layer, and calls draw(target entity, target, pass, view transform, projection matrix).
template<typename Draw>
void ForEach(entt::registry& registry, const RenderContext& context, const RenderLayer layer, const Draw& draw) {
    for (const auto [entity, target] : registry.view<const RenderTarget>().each()) {
        if (!IsViewpoint(registry, target.Viewpoint)) {
            continue;
        }
        for (const auto& pass : target.Passes) {
            if (pass.LayersMask.Layers.test(static_cast<std::size_t>(layer))) {
                context.Framebuffers.GetFramebuffer(target.FramebufferHandle)->BindWithoutClearing();
                draw(entity, target, pass, registry.get<const ViewTransform>(target.Viewpoint).Value, registry.get<const Projection>(target.Viewpoint).Matrix);
            }
        }
    }
}

// Culls the scene, on the GPU, for a target, and binds the result for drawing.
void CullAndBind(const entt::registry& registry, RenderContext& context, const RenderTarget& target);

}
