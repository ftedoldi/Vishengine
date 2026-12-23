#include "Inspector.h"

#include "Core/Reflection/FieldLimits.h"
#include "Core/Reflection/FieldTypes.h"
#include "Core/Reflection/Reflection.h"
#include "Editor/EntityNames.h"
#include "Editor/UI/EditorTheme.h"
#include "Editor/UI/EditorWidgets.h"

#include <glm/glm.hpp>
#include "imgui.h"

#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

constexpr VE::Reflection::FieldInfo NoInfo{};

constexpr VE::Reflection::ComponentInfo NoComponentInfo{};

// An enum with more values is shown read-only: their names are gathered on the stack, in each frame.
constexpr auto MaxEnumerators{32uz};

// The registered names are string literals, so their text ends with a zero.
const char* ToLabel(const std::string_view name) {
    return name.empty() ? "Unnamed" : name.data();
}

const VE::Reflection::FieldInfo& InfoOf(const entt::meta_data field) {
    const auto* const registered{static_cast<const VE::Reflection::FieldInfo*>(field.custom())};
    return registered != nullptr ? *registered : NoInfo;
}

const VE::Reflection::ComponentInfo& InfoOf(const entt::meta_type type) {
    const auto* const registered{static_cast<const VE::Reflection::ComponentInfo*>(type.custom())};
    return registered != nullptr ? *registered : NoComponentInfo;
}

// The texts of the infos are empty when they say nothing.
bool IsEmpty(const char* const text) {
    return text[0] == '\0';
}

const char* LabelOf(const entt::meta_type type) {
    const char* const label{InfoOf(type).Label};
    return IsEmpty(label) ? ToLabel(type.name()) : label;
}

struct Addable {
    const char* Label{};
    entt::meta_type Type{};
};

struct Look {
    EditorWidgets::Icon Icon{};
    ImVec4 Color{};
};

Look LookOf(const VE::Reflection::ComponentCategory category) {
    switch (category) {
        case VE::Reflection::ComponentCategory::General: return Look{.Icon = EditorWidgets::Icon::Entity, .Color = EditorTheme::Colors::Accent};
        case VE::Reflection::ComponentCategory::Physics: return Look{.Icon = EditorWidgets::Icon::Entity, .Color = EditorTheme::Colors::Physics};
        case VE::Reflection::ComponentCategory::Light: return Look{.Icon = EditorWidgets::Icon::PointLight, .Color = EditorTheme::Colors::Light};
        case VE::Reflection::ComponentCategory::DirectionalLight: return Look{.Icon = EditorWidgets::Icon::DirectionalLight, .Color = EditorTheme::Colors::Light};
        case VE::Reflection::ComponentCategory::Camera: return Look{.Icon = EditorWidgets::Icon::Camera, .Color = EditorTheme::Colors::Camera};
    }
    std::unreachable();
}

void DrawDescription(const char* const description) {
    ImGui::PushTextWrapPos(0.f);
    ImGui::TextColored(EditorTheme::Colors::TextMuted, "%s", description);
    ImGui::PopTextWrapPos();
}

// The fields without a group in a table, then each group under its title, in a table of its own.
bool DrawFields(const entt::meta_type type, entt::meta_any& component, const entt::registry& registry) {
    // A component without fields, as a tag, has no table.
    if (type.data().begin() == type.data().end()) {
        return false;
    }
    bool changed{false};
    if (EditorWidgets::BeginPropertyTable("Fields")) {
        for (auto&& [_, field] : type.data()) {
            if (IsEmpty(InfoOf(field).Group)) {
                changed |= VE::Inspector::DrawField(field, component, registry);
            }
        }
        EditorWidgets::EndPropertyTable();
    }
    std::string_view group{};
    bool isTableOpen{false};
    for (auto&& [_, field] : type.data()) {
        const char* const fieldGroup{InfoOf(field).Group};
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
            changed |= VE::Inspector::DrawField(field, component, registry);
        }
    }
    if (isTableOpen) {
        EditorWidgets::EndPropertyTable();
    }
    return changed;
}

// A button for each function registered with an ActionInfo. True when one was done on the component.
bool DrawActions(const entt::meta_type type, entt::meta_any& component) {
    bool done{false};
    for (auto&& [_, action] : type.func()) {
        const auto* const info{static_cast<const VE::Reflection::ActionInfo*>(action.custom())};
        if (info == nullptr) {
            continue;
        }
        // An action that cannot be called on the component gives back nothing, and is not done.
        if (ImGui::Button(info->Label != nullptr ? info->Label : ToLabel(action.name())) && action.invoke(component)) {
            done = true;
        }
        if (info->Tooltip != nullptr) {
            ImGui::SetItemTooltip("%s", info->Tooltip);
        }
    }
    return done;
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

// False when the value is of another type.
template<typename T>
bool DrawAs(const FieldStyle& style, entt::meta_any& value, bool& changed) {
    auto* const typed{value.try_cast<T>()};
    if (typed != nullptr) {
        changed = Draw(style, *typed);
    }
    return typed != nullptr;
}

// Nothing when the value is of none of the types.
template<typename... Types>
std::optional<bool> DrawPlain(const FieldStyle& style, entt::meta_any& value, VE::Reflection::TypeList<Types...>) {
    bool changed{false};
    const bool isDrawn{(DrawAs<Types>(style, value, changed) || ...)};
    return isDrawn ? std::optional{changed} : std::nullopt;
}

void DrawReadOnlyField(const char* const label, const entt::meta_any& value) {
    if (const auto* const count{value.try_cast<uint32_t>()}) {
        EditorWidgets::ReadOnlyProperty(label, std::to_string(*count).c_str());
    } else {
        EditorWidgets::ReadOnlyProperty(label, "No widget for this type");
    }
}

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
    if (const auto changed{DrawPlain(style, value, VE::Reflection::PlainFieldTypes{})}) {
        return *changed;
    }
    if (value.type().data().begin() != value.type().data().end()) {
        return DrawStructField(style.Label, value, registry);
    }
    EditorWidgets::ReadOnlyProperty(style.Label, "No widget for this type");
    return false;
}

}

namespace VE::Inspector {

bool DrawField(const entt::meta_data field, entt::meta_any& component, const entt::registry& registry) {
    const Reflection::FieldInfo& info{InfoOf(field)};
    const char* const label{IsEmpty(info.Label) ? ToLabel(field.name()) : info.Label};
    entt::meta_any value{field.get(component)};
    bool changed{false};
    if (field.is_const()) {
        DrawReadOnlyField(label, value);
    } else {
        changed = DrawValue({.Label = label, .Info = info, .Limits = Reflection::FindLimits(field, component)}, value, registry);
    }
    if (!IsEmpty(info.Tooltip)) {
        ImGui::SetItemTooltip("%s", info.Tooltip);
    }
    return changed && field.set(component, value);
}

void DrawComponents(entt::registry& registry, const entt::entity entity) {
    // Replaced and removed after the walk: a listener may add storages while they are walked.
    std::vector<entt::meta_any> changed{};
    std::vector<entt::meta_type> removed{};
    for (auto&& [_, storage] : registry.storage()) {
        if (!storage.contains(entity)) {
            continue;
        }
        const entt::meta_type type{entt::resolve(storage.info())};
        if (!type || !type.func(Reflection::ReplaceId) || InfoOf(type).IsHiddenInInspector) {
            continue;
        }
        const Reflection::ComponentInfo& info{InfoOf(type)};
        const auto [icon, color]{LookOf(info.Category)};
        bool removeRequested{false};
        const bool isRemovable{static_cast<bool>(type.func(Reflection::RemoveId))};
        const bool isOpen{EditorWidgets::BeginComponent(LabelOf(type), icon, color, isRemovable ? &removeRequested : nullptr)};
        if (removeRequested) {
            removed.push_back(type);
        }
        if (!isOpen) {
            continue;
        }
        if (!IsEmpty(info.Description)) {
            DrawDescription(info.Description);
        }
        // original refers to the component; edited is a copy.
        const entt::meta_any original{type.from_void(storage.value(entity))};
        entt::meta_any edited{original};
        bool isChanged{DrawFields(type, edited, registry)};
        isChanged |= DrawActions(type, edited);
        EditorWidgets::EndComponent();
        if (isChanged) {
            changed.push_back(std::move(edited));
        }
    }
    for (const auto& component : changed) {
        Reflection::Replace(registry, entity, component);
    }
    for (const auto type : removed) {
        Reflection::Remove(registry, entity, type);
    }
}

bool DrawAddMenuItems(entt::registry& registry, const entt::entity entity) {
    // Gathered only while the menu is open. The order of the registered types is that of a hash map.
    std::vector<Addable> addable{};
    for (auto&& [_, type] : entt::resolve()) {
        if (!InfoOf(type).IsHiddenInInspector && Reflection::CanAdd(registry, entity, type)) {
            addable.push_back(Addable{.Label = LabelOf(type), .Type = type});
        }
    }
    std::ranges::sort(addable, {}, [](const Addable& item) { return std::string_view{item.Label}; });
    for (const auto& [label, type] : addable) {
        if (ImGui::MenuItem(label)) {
            Reflection::Add(registry, entity, type);
        }
    }
    return !addable.empty();
}

}
