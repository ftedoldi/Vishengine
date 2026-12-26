#pragma once

#include "Rendering/RenderContext.h"

#include <entt/entt.hpp>

/**
 * \brief Brings the sky on the GPU up to date with its settings and with the sun. Without settings there is no light from it.
 */
// reads: SkySettings (resource), ShadowCascade, DirectionalLight, WorldTransform
// writes: Sky (GPU)
namespace SkySystem {

/**
 * \brief Runs in every frame, before what the sky lights is drawn.
 * \param registry The registry of the scene.
 * \param context What the rendering systems share.
 */
void Update(const entt::registry& registry, RenderContext& context);

}
