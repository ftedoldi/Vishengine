#pragma once

#include "Components/Projections.h"
#include "Components/RenderingComponents.h"
#include "Components/Transforms/ViewTransform.h"
#include "Coordinates/Transform.h"
#include "DataStructures/Frustum.h"
#include "Platform/Gpu/Framebuffer.h"
#include "Rendering/RenderContext.h"

#include <entt/entt.hpp>
#include <glm/glm.hpp>

#include <concepts>
#include <cstdint>

/**
 * \brief What the systems that draw a layer have in common. It reads View, ViewTransform and Projection.
 */
namespace RenderPasses {

/**
 * \brief How many vertices the triangle of FullScreenVertex.glsl has, which covers the whole image.
 */
constexpr uint32_t FullScreenVertices{3};

#pragma region Views

/**
 * \brief Tells whether the scene can be seen from an entity, such as a light, which may have been destroyed or have
 *  lost its components.
 * \param registry The registry of the scene.
 * \param entity The entity to look at, also null.
 * \return Whether the entity is there and has a ViewTransform and a Projection.
 */
[[nodiscard]] bool IsViewpoint(const entt::registry& registry, entt::entity entity);

/**
 * \brief A view that is being drawn, and how the scene is seen in it. Valid during the call that it is given to.
 */
struct DrawnView {
    /**
     * \brief The entity of the view.
     */
    entt::entity Entity{entt::null};
    const View& View;

    /**
     * \brief The framebuffer of the view. It is not bound.
     */
    const Framebuffer& Output;

    /**
     * \brief From the world to the space of the view.
     */
    const Transform& ViewTransform;

    /**
     * \brief From the space of the view to clip space.
     */
    const glm::mat4& ProjectionMatrix;
};

/**
 * \brief Goes through the views that show a layer. The ones without a framebuffer or a viewpoint are left out.
 * \tparam Draw A callable that takes a view.
 * \param registry The registry of the scene.
 * \param context What the rendering systems share.
 * \param layer The layer to draw.
 * \param draw Called for each view, to draw it.
 */
template<std::invocable<const DrawnView&> Draw>
void ForEach(const entt::registry& registry, const RenderContext& context, RenderLayer layer, const Draw& draw);

/**
 * \brief Finds which part of the scene is drawn in a view: the frustum of its viewpoint.
 * \param registry The registry of the scene.
 * \param view The view. Its viewpoint is one: see IsViewpoint().
 * \return The frustum, in the world.
 */
[[nodiscard]] Frustum GetCullingFrustum(const entt::registry& registry, const View& view);

/**
 * \brief Finds what a layer draws in the frustum of a view, and makes the next draws be of it.
 * \param registry The registry of the scene.
 * \param context What the rendering systems share. Its scene is up to date: see GpuScene::Update().
 * \param view The view. Its viewpoint is one: see IsViewpoint().
 * \param layer The layer that is drawn. What is hidden in it, by a HiddenInLayers, is left out.
 */
void CullAndBind(const entt::registry& registry, RenderContext& context, const View& view, RenderLayer layer);

/**
 * \brief Makes the next draws be of what CullAndBind() found in this frame for a view.
 * \param context What the rendering systems share.
 * \param view The view.
 */
void BindCulled(RenderContext& context, const View& view);

#pragma endregion

}

template<std::invocable<const RenderPasses::DrawnView&> Draw>
void RenderPasses::ForEach(const entt::registry& registry, const RenderContext& context, const RenderLayer layer, const Draw& draw) {
    for (const auto [entity, view] : registry.view<const View>().each()) {
        const auto* const framebuffer{context.Framebuffers.Get(view.Output)};
        if (framebuffer && view.Layers.Contains(layer) && IsViewpoint(registry, view.Viewpoint)) {
            draw(DrawnView{.Entity = entity,
                           .View = view,
                           .Output = *framebuffer,
                           .ViewTransform = registry.get<const ViewTransform>(view.Viewpoint).Value,
                           .ProjectionMatrix = registry.get<const Projection>(view.Viewpoint).Matrix});
        }
    }
}
