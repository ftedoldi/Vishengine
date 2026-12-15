#include "Inspector.h"

#include "Core/Reflection.h"
#include "EditorTheme.h"
#include "EditorWidgets.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <limits>
#include <string_view>
#include <utility>
#include <vector>

namespace {

// The registered names are string literals, so their text ends with a zero.
const char* ToLabel(const std::string_view name) {
    return name.empty() ? "Unnamed" : name.data();
}

}

namespace VE::Inspector {

bool DrawField(const entt::meta_data field, entt::meta_any& component) {
    entt::meta_any value{field.get(component)};
    const char* const label{ToLabel(field.name())};
    bool changed{false};
    if (auto* const number{value.try_cast<float>()}) {
        changed = EditorWidgets::FloatProperty(label, *number);
    } else if (auto* const flag{value.try_cast<bool>()}) {
        changed = EditorWidgets::BoolProperty(label, *flag);
    } else if (auto* const count{value.try_cast<uint32_t>()}) {
        changed = EditorWidgets::UintProperty(label, *count, 0, std::numeric_limits<uint32_t>::max());
    } else if (auto* const vector{value.try_cast<glm::vec3>()}) {
        changed = EditorWidgets::Vec3Property(label, *vector);
    } else {
        EditorWidgets::ReadOnlyProperty(label, "No widget for this type");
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
