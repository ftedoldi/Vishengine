#include "SkySystem.h"

#include "Resources/SkySettings.h"

#include <glm/vec3.hpp>

void SkySystem::Update(const entt::registry& registry, RenderContext& context) {
    const auto* const settings{registry.ctx().find<const SkySettings>()};
    context.Sky.Update(settings ? *settings : SkySettings{.Color = glm::vec3{0.f}}, context.Pipelines);
}
