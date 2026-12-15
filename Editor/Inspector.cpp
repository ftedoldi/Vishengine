#include "Inspector.h"

#include "Core/Reflection.h"
#include "EditorTheme.h"
#include "EditorWidgets.h"

#include <glm/glm.hpp>
#include "imgui.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

namespace {

constexpr VE::Reflection::FieldInfo NoInfo{};

// An enum with more values is shown read-only: their names are gathered on the stack, in each frame.
constexpr auto MaxEnumerators{32uz};

// The registered names are string literals, so their text ends with a zero.
const char* ToLabel(const std::string_view name) {
    return name.empty() ? "Unnamed" : name.data();
}

struct UintLimits {
    uint32_t Min{};
    uint32_t Max{};
};

// The limits of the info, for a field of whole numbers.
UintLimits ToUintLimits(const VE::Reflection::FieldInfo& info) {
    // An exact 0 is what was assigned to mean "no limits".
    if (info.Min == 0.f && info.Max == 0.f) {
        return UintLimits{.Min = 0, .Max = std::numeric_limits<uint32_t>::max()};
    }
    return UintLimits{.Min = static_cast<uint32_t>(info.Min), .Max = static_cast<uint32_t>(info.Max)};
}

bool DrawEnumField(const char* const label, entt::meta_any& value) {
    std::array<entt::meta_data, MaxEnumerators> constants{};
    std::array<const char*, MaxEnumerators> names{};
    auto count{0uz};
    int chosen{-1};
    for (auto&& [_, constant] : value.type().data()) {
        if (count == constants.size()) {
            EditorWidgets::ReadOnlyProperty(label, "Too many values");
            return false;
        }
        if (constant.get({}) == value) {
            chosen = static_cast<int>(count);
        }
        constants[count] = constant;
        names[count] = ToLabel(constant.name());
        ++count;
    }
    if (count == 0) {
        EditorWidgets::ReadOnlyProperty(label, "No values registered");
        return false;
    }
    if (!EditorWidgets::ChoiceProperty(label, chosen, std::span{names.data(), count})) {
        return false;
    }
    value = constants[static_cast<std::size_t>(chosen)].get({});
    return true;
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
        const auto [min, max]{ToUintLimits(info)};
        changed = EditorWidgets::UintProperty(label, *count, min, max);
    } else if (auto* const pair{value.try_cast<glm::vec2>()}) {
        changed = EditorWidgets::Vec2Property(label, *pair, info.Axes, 0.f, info.Speed, info.Min, info.Max, info.Format);
    } else if (auto* const counts{value.try_cast<glm::uvec2>()}) {
        const auto [min, max]{ToUintLimits(info)};
        changed = EditorWidgets::Uvec2Property(label, *counts, min, max, info.Axes);
    } else if (auto* const vector{value.try_cast<glm::vec3>()}) {
        changed = EditorWidgets::Vec3Property(label, *vector, 0.f, info.Speed, info.Format);
    } else if (value.type().is_enum()) {
        changed = DrawEnumField(label, value);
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
