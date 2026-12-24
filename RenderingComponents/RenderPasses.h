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
 * \brief Makes the next draws go where a layer is drawn, over what is already there: the scene in the light of the view,
 *  what helps to debug in the image that is shown.
 * \param framebuffer The framebuffer of a target that shows the layer: see VE::ViewImages.
 * \param layer The layer to draw.
 */
void BindFor(const Framebuffer& framebuffer, RenderLayer layer);

/**
 * \brief Draws in each target that shows a layer. The ones without a framebuffer or a viewpoint are left out.
 * \tparam Draw A callable that takes the entity of a target, the target, its view transform and its projection matrix.
 * \param registry The registry of the scene.
 * \param context What the rendering systems share.
 * \param layer The layer to draw.
 * \param draw Called for each target. Its framebuffer is bound for the layer: see BindFor().
 */
template<typename Draw>
    requires std::invocable<const Draw&, entt::entity, const RenderTarget&, const Transform&, const glm::mat4&>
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

template<typename Draw>
    requires std::invocable<const Draw&, entt::entity, const RenderTarget&, const Transform&, const glm::mat4&>
void RenderPasses::ForEach(const entt::registry& registry, const RenderContext& context, const RenderLayer layer, const Draw& draw) {
    for (const auto [entity, target] : registry.view<const RenderTarget>().each()) {
        const auto* const framebuffer{context.Framebuffers.Get(target.Output)};
        if (framebuffer && target.Layers.Contains(layer) && IsViewpoint(registry, target.Viewpoint)) {
            BindFor(*framebuffer, layer);
            draw(entity, target, registry.get<const ViewTransform>(target.Viewpoint).Value, registry.get<const Projection>(target.Viewpoint).Matrix);
        }
    }
}
