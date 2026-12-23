#include "EntityNames.h"

#include "Components/Camera/Camera.h"
#include "Components/Lights/DirectionalLight.h"
#include "Components/Lights/PointLight.h"
#include "Components/Name.h"

#include <format>

namespace EntityNames {

std::string GetDisplayName(const entt::registry& registry, const entt::entity entity) {
    if (const auto* const name{registry.try_get<Name>(entity)}; name && !name->Value.empty()) {
        return name->Value;
    }
    if (registry.all_of<PointLight>(entity)) {
        return "Point Light";
    }
    if (registry.all_of<DirectionalLight>(entity)) {
        return "Directional Light";
    }
    if (registry.all_of<Camera>(entity)) {
        return "Camera";
    }
    return std::format("Entity {}", entt::to_integral(entity));
}

}
