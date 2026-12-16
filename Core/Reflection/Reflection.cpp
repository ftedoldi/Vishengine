#include "Reflection.h"

namespace VE::Reflection {

bool Replace(entt::registry& registry, const entt::entity entity, const entt::meta_any& component) {
    const entt::meta_type type{component.type()};
    if (!type.func(ReplaceId)) {
        return false;
    }
    static_cast<void>(type.invoke(ReplaceId, {}, entt::forward_as_meta(registry), entity, component));
    return true;
}

bool Remove(entt::registry& registry, const entt::entity entity, const entt::meta_type type) {
    if (!type.func(RemoveId)) {
        return false;
    }
    static_cast<void>(type.invoke(RemoveId, {}, entt::forward_as_meta(registry), entity));
    return true;
}

bool Add(entt::registry& registry, const entt::entity entity, const entt::meta_type type) {
    if (!type.func(AddId)) {
        return false;
    }
    static_cast<void>(type.invoke(AddId, {}, entt::forward_as_meta(registry), entity));
    return true;
}

bool CanAdd(const entt::registry& registry, const entt::entity entity, const entt::meta_type type) {
    if (!type.func(CanAddId)) {
        return false;
    }
    const entt::meta_any answer{type.invoke(CanAddId, {}, entt::forward_as_meta(registry), entity)};
    const auto* const canAdd{answer.try_cast<bool>()};
    return canAdd != nullptr && *canAdd;
}

}
