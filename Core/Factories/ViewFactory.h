#pragma once

#include "AssetStores/Handle.h"
#include "Components/Lights/ShadowCascade.h"
#include "Components/RenderingComponents.h"
#include "Platform/Gpu/Framebuffer.h"

#include <entt/entt.hpp>

#include <initializer_list>

namespace ViewFactory {

#pragma region Views

/**
 * \brief Makes a view, which draws the lit scene and the sky behind it in every frame.
 * \param registry The registry of the scene.
 * \param viewpoint The entity the scene is seen from: a camera.
 * \param output The framebuffer to draw on.
 * \param otherLayers What else is drawn, over the scene.
 * \return The entity of the view: destroying it ends the view.
 */
entt::entity CreateView(entt::registry& registry, entt::entity viewpoint, Handle<Framebuffer> output, std::initializer_list<RenderLayer> otherLayers = {});

/**
 * \brief Makes the shadow map of a light for a part of the view, which is drawn in every frame. A light casts shadows
 *  when it has the ones of all the parts, and only one light at a time can.
 * \param registry The registry of the scene.
 * \param cascade The light, made by LightFactory::AddDirectionalLight(), and the part of the view.
 * \param output The framebuffer to draw on: a depth image of VE::Scene::ShadowMapSize.
 * \return The entity of the shadow map: destroying it ends the shadows of the light.
 */
entt::entity CreateShadowMap(entt::registry& registry, const ShadowCascade& cascade, Handle<Framebuffer> output);

#pragma endregion

}
