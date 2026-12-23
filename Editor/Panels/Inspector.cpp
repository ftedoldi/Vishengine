#include "Inspector.h"

#include "Core/Reflection/FieldLimits.h"
#include "Core/Reflection/Reflection.h"
#include "Editor/UI/EditorTheme.h"
#include "Editor/UI/EditorWidgets.h"

#include <glm/glm.hpp>
#include "imgui.h"

#include <algorithm>
#include <array>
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
bool DrawFields(const entt::meta_type type, entt::meta_any& component) {
    // A component without fields, as a tag, has no table.
    if (type.data().begin() == type.data().end()) {
        return false;
    }
    bool changed{false};
    if (EditorWidgets::BeginPropertyTable("Fields")) {
        for (auto&& [_, field] : type.data()) {
            if (IsEmpty(InfoOf(field).Group)) {
                changed |= VE::Inspector::DrawField(field, component);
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
            changed |= VE::Inspector::DrawField(field, component);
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

struct UintLimits {
    uint32_t Min{};
    uint32_t Max{};
};

// For a field of whole numbers.
UintLimits ToUintLimits(const std::optional<VE::Reflection::FieldLimits>& limits) {
    if (!limits) {
        return UintLimits{.Min = 0, .Max = std::numeric_limits<uint32_t>::max()};
    }
    return UintLimits{.Min = static_cast<uint32_t>(limits->Min), .Max = static_cast<uint32_t>(limits->Max)};
}

void DrawReadOnlyField(const char* const label, const entt::meta_any& value) {
    if (const auto* const count{value.try_cast<uint32_t>()}) {
        EditorWidgets::ReadOnlyProperty(label, std::to_string(*count).c_str());
    } else {
        EditorWidgets::ReadOnlyProperty(label, "No widget for this type");
    }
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
    const Reflection::FieldInfo& info{InfoOf(field)};
    const char* const label{IsEmpty(info.Label) ? ToLabel(field.name()) : info.Label};
    const auto limits{Reflection::FindLimits(field, component)};
    // The widgets take 0 and 0 for no limits.
    const auto [min, max]{limits.value_or(Reflection::FieldLimits{})};
    entt::meta_any value{field.get(component)};
    bool changed{false};
    if (field.is_const()) {
        DrawReadOnlyField(label, value);
    } else if (auto* const number{value.try_cast<float>()}) {
        changed = EditorWidgets::FloatProperty(label, *number, info.Speed, min, max, info.Format);
    } else if (auto* const flag{value.try_cast<bool>()}) {
        changed = EditorWidgets::BoolProperty(label, *flag);
    } else if (auto* const count{value.try_cast<uint32_t>()}) {
        const auto [fewest, most]{ToUintLimits(limits)};
        changed = EditorWidgets::UintProperty(label, *count, fewest, most);
    } else if (auto* const pair{value.try_cast<glm::vec2>()}) {
        changed = EditorWidgets::Vec2Property(label, *pair, info.Axes, 0.f, info.Speed, min, max, info.Format);
    } else if (auto* const counts{value.try_cast<glm::uvec2>()}) {
        const auto [fewest, most]{ToUintLimits(limits)};
        changed = EditorWidgets::Uvec2Property(label, *counts, fewest, most, info.Axes);
    } else if (auto* const threeCounts{value.try_cast<glm::uvec3>()}) {
        const auto [fewest, most]{ToUintLimits(limits)};
        changed = EditorWidgets::Uvec3Property(label, *threeCounts, fewest, most);
    } else if (auto* const color{info.IsColor ? value.try_cast<glm::vec3>() : nullptr}) {
        changed = EditorWidgets::ColorProperty(label, *color);
    } else if (auto* const vector{value.try_cast<glm::vec3>()}) {
        changed = EditorWidgets::Vec3Property(label, *vector, 0.f, info.Speed, min, max, info.Format);
    } else if (value.type().is_enum()) {
        changed = DrawEnumField(label, value);
    } else {
        EditorWidgets::ReadOnlyProperty(label, "No widget for this type");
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
        bool isChanged{DrawFields(type, edited)};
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
