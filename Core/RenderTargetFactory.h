#pragma once

#include "Components/RenderingComponents.h"

#include <entt/entt.hpp>

#include <initializer_list>

namespace RenderTargetFactory {

// Draws the lit scene into the main framebuffer, as seen by viewpoint. Returns the entity of the target.
entt::entity CreateMain(entt::registry& registry, entt::entity viewpoint, std::initializer_list<RenderLayer> otherLayers = {});

// Fills the shadow map, as seen by a light.
entt::entity CreateShadowMap(entt::registry& registry, entt::entity light);

}
