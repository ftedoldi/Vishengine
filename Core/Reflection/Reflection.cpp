#include "Reflection.h"

#include <algorithm>

namespace {

constexpr VE::Reflection::FieldInfo NoFieldInfo{};

constexpr VE::Reflection::ComponentInfo NoComponentInfo{};

}

namespace VE::Reflection {

const FieldInfo& GetInfo(const entt::meta_data field) {
    const auto* const registered{static_cast<const FieldInfo*>(field.custom())};
    return registered != nullptr ? *registered : NoFieldInfo;
}

const ComponentInfo& GetInfo(const entt::meta_type type) {
    const auto* const registered{static_cast<const ComponentInfo*>(type.custom())};
    return registered != nullptr ? *registered : NoComponentInfo;
}

bool HasFields(const entt::meta_type type) {
    return type.data().begin() != type.data().end();
}

std::vector<entt::meta_type> FindTypesWith(const entt::id_type function) {
    std::vector<entt::meta_type> types{};
    for (auto&& [_, type] : entt::resolve()) {
        if (type.func(function)) {
            types.push_back(type);
        }
    }
    // EnTT keeps them in an order that changes as types are added.
    std::ranges::sort(types, {}, [](const entt::meta_type& type) { return type.name(); });
    return types;
}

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

entt::meta_any FindSettings(const entt::registry& registry, const entt::meta_type type) {
    if (!type.func(FindSettingsId)) {
        return {};
    }
    // A pointer to them, null when the scene has none.
    const entt::meta_any found{type.invoke(FindSettingsId, {}, entt::forward_as_meta(registry))};
    return *found;
}

bool ChangeSettings(entt::registry& registry, const entt::meta_any& settings) {
    const entt::meta_type type{settings.type()};
    if (!type.func(ChangeSettingsId)) {
        return false;
    }
    static_cast<void>(type.invoke(ChangeSettingsId, {}, entt::forward_as_meta(registry), settings));
    return true;
}

}
