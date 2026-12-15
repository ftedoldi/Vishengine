#include "Inspector.h"

#include "Core/Reflection.h"
#include "EditorTheme.h"
#include "EditorWidgets.h"

#include <glm/glm.hpp>
#include "imgui.h"

#include <cstdint>
#include <limits>
#include <string_view>
#include <utility>
#include <vector>

namespace {

constexpr VE::Reflection::FieldInfo NoInfo{};

// The registered names are string literals, so their text ends with a zero.
const char* ToLabel(const std::string_view name) {
    return name.empty() ? "Unnamed" : name.data();
}

bool DrawUintField(const char* const label, uint32_t& value, const VE::Reflection::FieldInfo& info) {
    // An exact 0 is what was assigned to mean "no limits".
    if (info.Min == 0.f && info.Max == 0.f) {
        return EditorWidgets::UintProperty(label, value, 0, std::numeric_limits<uint32_t>::max());
    }
    return EditorWidgets::UintProperty(label, value, static_cast<uint32_t>(info.Min), static_cast<uint32_t>(info.Max));
}

}

namespace VE::Inspector {

bool DrawField(const entt::meta_data field, entt::meta_any& component) {
    const auto* const registered{static_cast<const Reflection::FieldInfo*>(field.custom())};
    const Reflection::FieldInfo& info{registered != nullptr ? *registered : NoInfo};
    const char* const label{info.Label != nullptr ? info.Label : ToLabel(field.name())};
    entt::meta_any value{field.get(component)};
    bool changed{false};
    if (auto* const number{value.try_cast<float>()}) {
        changed = EditorWidgets::FloatProperty(label, *number, info.Speed, info.Min, info.Max, info.Format);
    } else if (auto* const flag{value.try_cast<bool>()}) {
        changed = EditorWidgets::BoolProperty(label, *flag);
    } else if (auto* const count{value.try_cast<uint32_t>()}) {
        changed = DrawUintField(label, *count, info);
    } else if (auto* const vector{value.try_cast<glm::vec3>()}) {
        changed = EditorWidgets::Vec3Property(label, *vector, 0.f, info.Speed, info.Format);
    } else {
        EditorWidgets::ReadOnlyProperty(label, "No widget for this type");
    }
    if (info.Tooltip != nullptr) {
        ImGui::SetItemTooltip("%s", info.Tooltip);
    }
    return changed && field.set(component, value);
}

void DrawComponents(entt::registry& registry, const entt::entity entity) {
    // Replaced after the walk: a listener may add storages while they are walked.
    std::vector<entt::meta_any> changed{};
    for (auto&& [_, storage] : registry.storage()) {
        if (!storage.contains(entity)) {
            continue;
        }
        const entt::meta_type type{entt::resolve(storage.info())};
        if (!type || !type.func(Reflection::ReplaceId)) {
            continue;
        }
        if (!EditorWidgets::BeginComponent(ToLabel(type.name()), EditorWidgets::Icon::Entity, EditorTheme::Colors::Accent)) {
            continue;
        }
        // original refers to the component; edited is a copy.
        const entt::meta_any original{type.from_void(storage.value(entity))};
        entt::meta_any edited{original};
        bool isChanged{false};
        if (EditorWidgets::BeginPropertyTable("Fields")) {
            for (auto&& [_, field] : type.data()) {
                isChanged |= DrawField(field, edited);
            }
            EditorWidgets::EndPropertyTable();
        }
        EditorWidgets::EndComponent();
        if (isChanged) {
            changed.push_back(std::move(edited));
        }
    }
    for (const auto& component : changed) {
        Reflection::Replace(registry, entity, component);
    }
}

}
