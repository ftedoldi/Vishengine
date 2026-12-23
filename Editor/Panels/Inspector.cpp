#include "Inspector.h"

#include "Core/Reflection/Annotations.h"
#include "Core/Reflection/Reflection.h"
#include "Editor/Panels/FieldWidgets.h"
#include "Editor/UI/EditorTheme.h"
#include "Editor/UI/EditorWidgets.h"

#include "imgui.h"

#include <algorithm>
#include <string_view>
#include <utility>
#include <vector>

namespace {

// The label of a registered type is never empty: the reflection makes it from the name.
const char* LabelOf(const entt::meta_type type) {
    return VE::Reflection::GetInfo(type).Label;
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

// A button for each function registered with an ActionInfo. True when one was done.
bool DrawActions(const entt::meta_type type, entt::meta_any& object) {
    bool done{false};
    for (auto&& [_, action] : type.func()) {
        const auto* const info{static_cast<const VE::Reflection::ActionInfo*>(action.custom())};
        if (info == nullptr) {
            continue;
        }
        // An action that cannot be called on the object gives back nothing, and is not done.
        if (ImGui::Button(info->Label) && action.invoke(object)) {
            done = true;
        }
        if (info->Tooltip != nullptr) {
            ImGui::SetItemTooltip("%s", info->Tooltip);
        }
    }
    return done;
}

// The section of a component, or of the settings of the scene. The object gets what the user chooses: it is empty for a tag, of which
// EnTT keeps none. When removeRequested is null the user cannot remove it.
bool DrawSection(const entt::meta_type type, entt::meta_any& object, const entt::registry& registry, bool* const removeRequested) {
    const VE::Reflection::ComponentInfo& info{VE::Reflection::GetInfo(type)};
    const auto [icon, color]{LookOf(info.Category)};
    if (!EditorWidgets::BeginComponent(info.Label, icon, color, removeRequested)) {
        return false;
    }
    if (info.Description[0] != '\0') {
        DrawDescription(info.Description);
    }
    bool isChanged{VE::Inspector::DrawFields(object, registry)};
    isChanged |= DrawActions(type, object);
    EditorWidgets::EndComponent();
    return isChanged;
}

}

namespace VE::Inspector {

void DrawComponents(entt::registry& registry, const entt::entity entity) {
    // Replaced and removed after the walk: a listener may add storages while they are walked.
    std::vector<entt::meta_any> changed{};
    std::vector<entt::meta_type> removed{};
    for (auto&& [_, storage] : registry.storage()) {
        const entt::meta_type type{storage.contains(entity) ? entt::resolve(storage.info()) : entt::meta_type{}};
        if (!type || !type.func(Reflection::ReplaceId) || Reflection::GetInfo(type).IsHiddenInInspector) {
            continue;
        }
        // component refers to the component; edited is a copy.
        const entt::meta_any component{type.from_void(storage.value(entity))};
        entt::meta_any edited{component};
        bool removeRequested{false};
        if (DrawSection(type, edited, registry, type.func(Reflection::RemoveId) ? &removeRequested : nullptr)) {
            changed.push_back(std::move(edited));
        }
        if (removeRequested) {
            removed.push_back(type);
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
    // Gathered only while the menu is open.
    std::vector<Addable> addable{};
    for (const auto type : Reflection::FindTypesWith(Reflection::AddId)) {
        if (!Reflection::GetInfo(type).IsHiddenInInspector && Reflection::CanAdd(registry, entity, type)) {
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

bool DrawSettings(entt::registry& registry) {
    const auto types{Reflection::FindTypesWith(Reflection::ChangeSettingsId)};
    for (const auto type : types) {
        const auto settings{Reflection::FindSettings(registry, type)};
        // A copy. A scene that has none yet gets them when the user changes the default ones.
        entt::meta_any edited{settings ? settings : type.construct()};
        if (DrawSection(type, edited, registry, nullptr)) {
            Reflection::ChangeSettings(registry, edited);
        }
    }
    return !types.empty();
}

}
