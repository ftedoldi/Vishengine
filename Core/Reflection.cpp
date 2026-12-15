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

}
