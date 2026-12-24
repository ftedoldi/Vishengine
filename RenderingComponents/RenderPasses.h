#pragma once

#include "Components/Projections.h"
#include "Components/RenderingComponents.h"
#include "Components/Transforms/ViewTransform.h"
#include "Coordinates/Transform.h"
#include "DataStructures/Frustum.h"
#include "Platform/Gpu/Framebuffer.h"
#include "RenderingComponents/RenderContext.h"

#include <entt/entt.hpp>
#include <glm/glm.hpp>

#include <concepts>
#include <cstdint>

/**
 * \brief What the systems that draw a layer have in common. It reads RenderTarget, ViewTransform and Projection.
 */
namespace RenderPasses {

/**
 * \brief How many vertices the triangle of FullScreenVertex.glsl has, which covers the whole image.
 */
constexpr uint32_t FullScreenVertices{3};

#pragma region Targets

/**
 * \brief Tells whether the scene can be seen from an entity, such as a light, which may have been destroyed or have
 *  lost its components.
 * \param registry The registry of the scene.
 * \param entity The entity to look at, also null.
 * \return Whether the entity is there and has a ViewTransform and a Projection.
 */
[[nodiscard]] bool IsViewpoint(const entt::registry& registry, entt::entity entity);

/**
 * \brief A target that is being drawn, and how the scene is seen in it. Valid during the call that it is given to.
 */
struct DrawnTarget {
    /**
     * \brief The entity of the target.
     */
    entt::entity Entity{entt::null};
    const RenderTarget& Target;

    /**
     * \brief The framebuffer of the target. It is not bound.
     */
    const Framebuffer& Output;

    /**
     * \brief From the world to the view.
     */
    const Transform& ViewTransform;

    /**
     * \brief From the view to clip space.
     */
    const glm::mat4& ProjectionMatrix;
};

/**
 * \brief Goes through the targets that show a layer. The ones without a framebuffer or a viewpoint are left out.
 * \tparam Draw A callable that takes a target.
 * \param registry The registry of the scene.
 * \param context What the rendering systems share.
 * \param layer The layer to draw.
 * \param draw Called for each target, to draw it.
 */
template<std::invocable<const DrawnTarget&> Draw>
void ForEach(const entt::registry& registry, const RenderContext& context, RenderLayer layer, const Draw& draw);

/**
 * \brief Finds which part of the scene is drawn in a target: the frustum of its viewpoint.
 * \param registry The registry of the scene.
 * \param target The target. Its viewpoint is one: see IsViewpoint().
 * \return The frustum, in the world.
 */
[[nodiscard]] Frustum GetCullingFrustum(const entt::registry& registry, const RenderTarget& target);

/**
 * \brief Makes the next draws be of what a layer draws in the frustum of a target.
 * \param registry The registry of the scene.
 * \param context What the rendering systems share. Its scene is up to date: see GpuScene::Update().
 * \param target The target. Its viewpoint is one: see IsViewpoint().
 * \param layer The layer that is drawn. What is hidden in it, by a HiddenInLayers, is left out.
 */
void CullAndBind(const entt::registry& registry, RenderContext& context, const RenderTarget& target, RenderLayer layer);

#pragma endregion

}

template<std::invocable<const RenderPasses::DrawnTarget&> Draw>
void RenderPasses::ForEach(const entt::registry& registry, const RenderContext& context, const RenderLayer layer, const Draw& draw) {
    for (const auto [entity, target] : registry.view<const RenderTarget>().each()) {
        const auto* const framebuffer{context.Framebuffers.Get(target.Output)};
        if (framebuffer && target.Layers.Contains(layer) && IsViewpoint(registry, target.Viewpoint)) {
            draw(DrawnTarget{.Entity = entity,
                             .Target = target,
                             .Output = *framebuffer,
                             .ViewTransform = registry.get<const ViewTransform>(target.Viewpoint).Value,
                             .ProjectionMatrix = registry.get<const Projection>(target.Viewpoint).Matrix});
        }
    }
}
