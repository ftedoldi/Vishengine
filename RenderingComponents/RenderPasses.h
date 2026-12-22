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

/// @brief What the systems that draw a layer have in common.
/// They read: RenderTarget, ViewTransform, Projection.
namespace RenderPasses {

#pragma region Targets

/// @brief Whether a scene can be seen from an entity, e.g. a light, which may have been destroyed or have lost its components.
[[nodiscard]] bool IsViewpoint(const entt::registry& registry, entt::entity entity);

/// @brief Binds the framebuffer of each target with the layer, and calls draw(target entity, target, view transform, projection matrix).
template<typename Draw>
    requires std::invocable<const Draw&, entt::entity, const RenderTarget&, const Transform&, const glm::mat4&>
void ForEach(const entt::registry& registry, const RenderContext& context, RenderLayer layer, const Draw& draw);

/// @brief What is drawn in a target: the frustum of its culling viewpoint if it has one, otherwise of its viewpoint.
/// @pre Its viewpoint is one: see IsViewpoint().
[[nodiscard]] Frustum GetCullingFrustum(const entt::registry& registry, const RenderTarget& target);

/// @brief The next draws are of the instances that are in the frustum of a target.
void CullAndBind(const entt::registry& registry, RenderContext& context, const RenderTarget& target);

#pragma endregion

}

template<typename Draw>
    requires std::invocable<const Draw&, entt::entity, const RenderTarget&, const Transform&, const glm::mat4&>
void RenderPasses::ForEach(const entt::registry& registry, const RenderContext& context, const RenderLayer layer, const Draw& draw) {
    for (const auto [entity, target] : registry.view<const RenderTarget>().each()) {
        const auto* const framebuffer{context.Framebuffers.Get(target.Output)};
        if (framebuffer && target.Layers.Contains(layer) && IsViewpoint(registry, target.Viewpoint)) {
            framebuffer->BindWithoutClearing();
            draw(entity, target, registry.get<const ViewTransform>(target.Viewpoint).Value, registry.get<const Projection>(target.Viewpoint).Matrix);
        }
    }
}
