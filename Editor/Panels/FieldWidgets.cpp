#include "FieldWidgets.h"

#include "Core/Reflection/Annotations.h"
#include "Core/Reflection/FieldLimits.h"
#include "Core/Reflection/FieldTypes.h"
#include "Core/Reflection/Reflection.h"
#include "Editor/EntityNames.h"
#include "Editor/UI/EditorWidgets.h"

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include "imgui.h"

#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace {

// An enum with more values is shown read-only: their names are gathered on the stack, in each frame.
constexpr auto MaxEnumerators{32uz};

// The texts of the infos are empty when they say nothing.
bool IsEmpty(const char* const text) {
    return text[0] == '\0';
}

// The registered names are string literals, so their text ends with a zero.
const char* ToLabel(const std::string_view name) {
    return name.empty() ? "Unnamed" : name.data();
}

// How a field is shown, whatever its type.
struct FieldStyle {
    const char* Label{};
    const VE::Reflection::FieldInfo& Info;
    std::optional<VE::Reflection::FieldLimits> Limits{};
};

// For the widgets of numbers, which take 0 and 0 for no limits.
VE::Reflection::FieldLimits GetFloatLimits(const FieldStyle& style) {
    return style.Limits.value_or(VE::Reflection::FieldLimits{});
}

template<std::integral T>
struct WholeLimits {
    T Min{};
    T Max{};
};

template<std::integral T>
WholeLimits<T> GetWholeLimits(const FieldStyle& style) {
    if (!style.Limits) {
        return {.Min = std::numeric_limits<T>::min(), .Max = std::numeric_limits<T>::max()};
    }
    return {.Min = static_cast<T>(style.Limits->Min), .Max = static_cast<T>(style.Limits->Max)};
}

#pragma region A widget for each plain type

// One for each of VE::Reflection::PlainFieldTypes: a type of the list without one does not compile.

bool Draw(const FieldStyle& style, bool& value) {
    return EditorWidgets::BoolProperty(style.Label, value);
}

bool Draw(const FieldStyle& style, float& value) {
    const auto [min, max]{GetFloatLimits(style)};
    return EditorWidgets::FloatProperty(style.Label, value, style.Info.Speed, min, max, style.Info.Format);
}

bool Draw(const FieldStyle& style, uint32_t& value) {
    const auto [min, max]{GetWholeLimits<uint32_t>(style)};
    return EditorWidgets::UintProperty(style.Label, value, min, max);
}

bool Draw(const FieldStyle& style, int32_t& value) {
    const auto [min, max]{GetWholeLimits<int32_t>(style)};
    return EditorWidgets::IntProperty(style.Label, value, min, max);
}

bool Draw(const FieldStyle& style, glm::vec2& value) {
    const auto [min, max]{GetFloatLimits(style)};
    return EditorWidgets::Vec2Property(style.Label, value, style.Info.Axes, 0.f, style.Info.Speed, min, max, style.Info.Format);
}

bool Draw(const FieldStyle& style, glm::vec3& value) {
    if (style.Info.IsColor) {
        return EditorWidgets::ColorProperty(style.Label, value);
    }
    const auto [min, max]{GetFloatLimits(style)};
    return EditorWidgets::Vec3Property(style.Label, value, 0.f, style.Info.Speed, min, max, style.Info.Format);
}

bool Draw(const FieldStyle& style, glm::vec4& value) {
    if (style.Info.IsColor) {
        return EditorWidgets::ColorProperty(style.Label, value);
    }
    const auto [min, max]{GetFloatLimits(style)};
    return EditorWidgets::Vec4Property(style.Label, value, style.Info.Speed, min, max, style.Info.Format);
}

bool Draw(const FieldStyle& style, glm::uvec2& value) {
    const auto [min, max]{GetWholeLimits<uint32_t>(style)};
    return EditorWidgets::Uvec2Property(style.Label, value, min, max, style.Info.Axes);
}

bool Draw(const FieldStyle& style, glm::uvec3& value) {
    const auto [min, max]{GetWholeLimits<uint32_t>(style)};
    return EditorWidgets::Uvec3Property(style.Label, value, min, max);
}

bool Draw(const FieldStyle& style, glm::quat& value) {
    return EditorWidgets::RotationProperty(style.Label, value);
}

bool Draw(const FieldStyle& style, std::string& value) {
    return EditorWidgets::TextProperty(style.Label, value);
}

#pragma endregion

bool DrawEntityField(const char* const label, entt::entity& entity, const entt::registry& registry) {
    // It may have been destroyed.
    const auto name{registry.valid(entity) ? EntityNames::GetDisplayName(registry, entity) : std::string{entity == entt::null ? "None" : "Not there any more"}};
    return EditorWidgets::EntityProperty(label, entity, name.c_str());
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

// The fields of a struct, under its name.
bool DrawStructField(const char* const label, entt::meta_any& value, const entt::registry& registry) {
    bool changed{false};
    EditorWidgets::BeginPropertyGroup(label);
    for (auto&& [_, field] : value.type().data()) {
        changed |= VE::Inspector::DrawField(field, value, registry);
    }
    EditorWidgets::EndPropertyGroup();
    return changed;
}

bool DrawValue(const FieldStyle& style, entt::meta_any& value, const entt::registry& registry) {
    if (auto* const entity{value.try_cast<entt::entity>()}) {
        return DrawEntityField(style.Label, *entity, registry);
    }
    if (value.type().is_enum()) {
        return DrawEnumField(style.Label, value);
    }
    bool changed{false};
    if (VE::Reflection::VisitPlainValue(value, [&](auto& typed) { changed = Draw(style, typed); })) {
        return changed;
    }
    if (VE::Reflection::HasFields(value.type())) {
        return DrawStructField(style.Label, value, registry);
    }
    EditorWidgets::ReadOnlyProperty(style.Label, "No widget for this type");
    return false;
}

// The fields that are declared in a group, each group under its title in a table of its own.
bool DrawGroups(entt::meta_any& object, const entt::registry& registry) {
    bool changed{false};
    std::string_view group{};
    bool isTableOpen{false};
    for (auto&& [_, field] : object.type().data()) {
        const char* const fieldGroup{VE::Reflection::GetInfo(field).Group};
        if (IsEmpty(fieldGroup)) {
            continue;
        }
        if (fieldGroup != group) {
            if (isTableOpen) {
                EditorWidgets::EndPropertyTable();
            }
            ImGui::SeparatorText(fieldGroup);
            isTableOpen = EditorWidgets::BeginPropertyTable(fieldGroup);
            group = fieldGroup;
        }
        if (isTableOpen) {
            changed |= VE::Inspector::DrawField(field, object, registry);
        }
    }
    if (isTableOpen) {
        EditorWidgets::EndPropertyTable();
    }
    return changed;
}

}

namespace VE::Inspector {

bool DrawField(const entt::meta_data field, entt::meta_any& object, const entt::registry& registry) {
    const Reflection::FieldInfo& info{Reflection::GetInfo(field)};
    const char* const label{IsEmpty(info.Label) ? ToLabel(field.name()) : info.Label};
    entt::meta_any value{field.get(object)};
    // One that is only computed has the same widget, which cannot be used.
    ImGui::BeginDisabled(field.is_const());
    const bool changed{DrawValue({.Label = label, .Info = info, .Limits = Reflection::FindLimits(field, object)}, value, registry)};
    ImGui::EndDisabled();
    if (!IsEmpty(info.Tooltip)) {
        ImGui::SetItemTooltip("%s", info.Tooltip);
    }
    return changed && field.set(object, value);
}

bool DrawFields(entt::meta_any& object, const entt::registry& registry) {
    // One without fields, as a tag, has no table.
    if (!Reflection::HasFields(object.type())) {
        return false;
    }
    bool changed{false};
    if (EditorWidgets::BeginPropertyTable("Fields")) {
        for (auto&& [_, field] : object.type().data()) {
            if (IsEmpty(Reflection::GetInfo(field).Group)) {
                changed |= DrawField(field, object, registry);
            }
        }
        EditorWidgets::EndPropertyTable();
    }
    changed |= DrawGroups(object, registry);
    return changed;
}

}
