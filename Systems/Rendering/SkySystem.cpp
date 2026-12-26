#include "SkySystem.h"

#include "Rendering/SceneLights.h"
#include "Rendering/SkyData.h"
#include "Resources/SkySettings.h"

#include <glm/vec3.hpp>

void SkySystem::Update(const entt::registry& registry, RenderContext& context) {
    const auto* const settings{registry.ctx().find<const SkySettings>()};
    context.Sky.Update(MakeSkyData(settings ? *settings : SkySettings{.Kind = SkyKind::Color, .Color = glm::vec3{0.f}}, VE::Scene::FindSun(registry)), context.Pipelines);
}
