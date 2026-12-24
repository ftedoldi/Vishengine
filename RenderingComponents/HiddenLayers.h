#pragma once

#include <entt/entt.hpp>

#include <cstdint>

namespace VE::Scene {

/**
 * \brief Finds the layers that do not draw an entity: the ones of its HiddenInLayers, and of the one of its node.
 * \param registry The registry of the scene.
 * \param entity A mesh entity, or any other. One that is gone is hidden in none.
 * \param leavingOut An entity whose HiddenInLayers does not count, such as one that is being removed.
 * \return A bit for each RenderLayer.
 */
[[nodiscard]] uint32_t FindHiddenLayers(const entt::registry& registry, entt::entity entity, entt::entity leavingOut = entt::null);

}
