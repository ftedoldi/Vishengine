#pragma once

#include "AssetStores/Handle.h"
#include "Components/RenderingComponents.h"
#include "Platform/Gpu/Framebuffer.h"

#include <entt/entt.hpp>

#include <initializer_list>

namespace RenderTargetFactory {

#pragma region Render targets

// Draws the lit scene into output, as seen by viewpoint, and the other layers over it. Returns the entity of the target.
entt::entity CreateView(entt::registry& registry, entt::entity viewpoint, Handle<Framebuffer> output, std::initializer_list<RenderLayer> otherLayers = {});

// Draws the shadow map of a light into output.
entt::entity CreateShadowMap(entt::registry& registry, entt::entity light, Handle<Framebuffer> output);

#pragma endregion

}
