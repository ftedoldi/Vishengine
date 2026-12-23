#include "SceneReader.h"

#include "Core/Log.h"
#include "Core/Reflection/Reflection.h"
#include "Core/Serialization/FieldValues.h"
#include "Core/Serialization/SceneFormat.h"

#include <ankerl/unordered_dense.h>
#include <yyjson.h>

#include <cstddef>
#include <cstdint>
#include <format>
#include <limits>
#include <memory>
#include <ranges>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace {

using VE::Serialization::NumberedEntities;

using Document = std::unique_ptr<yyjson_doc, std::integral_constant<decltype(&yyjson_doc_free), &yyjson_doc_free>>;

// An entity of the file: its number, and an object of JSON with its components.
struct FileEntity {
    uint32_t Number{};
    yyjson_val* Components{};
};

// A component of the file that is not on its entity yet.
struct FileComponent {
    entt::meta_type Type{};
    yyjson_val* Fields{};
};

// By value: the library asks for a text that it could write in.
std::expected<Document, std::string> Parse(std::string text) {
    yyjson_read_err error{};
    Document document{yyjson_read_opts(text.data(), text.size(), YYJSON_READ_ALLOW_INVALID_UNICODE | YYJSON_READ_ALLOW_BOM, nullptr, &error)};
    if (document) {
        return document;
    }
    std::size_t line{0};
    std::size_t column{0};
    std::size_t character{0};
    yyjson_locate_pos(text.data(), text.size(), error.pos, &line, &column, &character);
    return std::unexpected{std::format("line {}, column {}: {}", line, column, error.msg)};
}

// The whole list is checked before an entity is made: a text that is not a scene leaves the registry as it was.
std::expected<std::vector<FileEntity>, std::string> ReadEntities(yyjson_val* const root) {
    auto* const version{yyjson_obj_get(root, VE::SceneFormat::VersionKey)};
    auto* const list{yyjson_obj_get(root, VE::SceneFormat::EntitiesKey)};
    if (!yyjson_is_uint(version) || !yyjson_is_arr(list)) {
        return std::unexpected{std::string{"it is not a scene"}};
    }
    if (yyjson_get_uint(version) > VE::SceneFormat::Version) {
        return std::unexpected{std::format("it has version {}, and this program reads up to {}", yyjson_get_uint(version), VE::SceneFormat::Version)};
    }
    std::vector<FileEntity> entities{};
    entities.reserve(yyjson_arr_size(list));
    ankerl::unordered_dense::set<uint64_t> numbers{};
    yyjson_arr_iter elements{yyjson_arr_iter_with(list)};
    while (auto* const element{yyjson_arr_iter_next(&elements)}) {
        auto* const number{yyjson_obj_get(element, VE::SceneFormat::NumberKey)};
        auto* const components{yyjson_obj_get(element, VE::SceneFormat::ComponentsKey)};
        if (!yyjson_is_uint(number) || yyjson_get_uint(number) > std::numeric_limits<uint32_t>::max() || !yyjson_is_obj(components)) {
            return std::unexpected{std::format("the entity in place {} of the list has no number or no components", entities.size())};
        }
        if (!numbers.insert(yyjson_get_uint(number)).second) {
            return std::unexpected{std::format("two entities have the number {}", yyjson_get_uint(number))};
        }
        entities.push_back({.Number = static_cast<uint32_t>(yyjson_get_uint(number)), .Components = components});
    }
    return entities;
}

// Null when there is none with that name.
yyjson_val* FindFields(yyjson_val* const json, const entt::meta_type type) {
    return yyjson_obj_getn(json, type.name().data(), type.name().size());
}

void WarnAboutUnknownSettings(yyjson_val* const json) {
    yyjson_obj_iter members{yyjson_obj_iter_with(json)};
    while (auto* const key{yyjson_obj_iter_next(&members)}) {
        const std::string_view name{yyjson_get_str(key), yyjson_get_len(key)};
        const entt::meta_type type{entt::resolve(entt::hashed_string::value(name.data(), name.size()))};
        if (!type || !type.func(VE::Reflection::ChangeSettingsId) || !yyjson_is_obj(yyjson_obj_iter_get_val(key))) {
            Log::Warning("The settings {} are not loaded: this program does not have them", name);
        }
    }
}

// All the ones that the program has: what the file does not say takes its default, and not the value of the scene before.
void LoadSettings(entt::registry& registry, yyjson_val* const json, const NumberedEntities& entities) {
    WarnAboutUnknownSettings(json);
    for (const auto& type : VE::Reflection::FindTypesWith(VE::Reflection::ChangeSettingsId)) {
        auto* const fields{FindFields(json, type)};
        if (fields == nullptr && !VE::Reflection::FindSettings(registry, type)) {
            continue;
        }
        entt::meta_any settings{type.construct()};
        if (yyjson_is_obj(fields)) {
            VE::Serialization::ReadFields(fields, settings, entities);
        }
        VE::Reflection::ChangeSettings(registry, settings);
    }
}

std::vector<FileComponent> FindTypes(const FileEntity& entity) {
    std::vector<FileComponent> components{};
    yyjson_obj_iter members{yyjson_obj_iter_with(entity.Components)};
    while (auto* const key{yyjson_obj_iter_next(&members)}) {
        const std::string_view name{yyjson_get_str(key), yyjson_get_len(key)};
        const entt::meta_type type{entt::resolve(entt::hashed_string::value(name.data(), name.size()))};
        auto* const fields{yyjson_obj_iter_get_val(key)};
        if (!type || !type.func(VE::Reflection::ReplaceId)) {
            Log::Warning("The component {} of the entity {} is not loaded: this program does not have it", name, entity.Number);
        } else if (!yyjson_is_obj(fields)) {
            Log::Warning("The component {} of the entity {} is not loaded: it has no fields between braces", name, entity.Number);
        } else {
            components.push_back({.Type = type, .Fields = fields});
        }
    }
    return components;
}

// False when the entity cannot have the component, or not before another one.
bool LoadComponent(entt::registry& registry, const entt::entity entity, const FileComponent& component, const NumberedEntities& entities) {
    const auto& [type, fields]{component};
    const auto* pool{registry.storage(type.info().hash())};
    if (pool == nullptr || !pool->contains(entity)) {
        if (!VE::Reflection::CanAdd(registry, entity, type)) {
            return false;
        }
        VE::Reflection::Add(registry, entity, type);
        pool = registry.storage(type.info().hash());
    }
    // A tag has nothing else to say.
    if (VE::Reflection::HasFields(type)) {
        const entt::meta_any original{type.from_void(pool->value(entity))};
        entt::meta_any loaded{original};
        VE::Serialization::ReadFields(fields, loaded, entities);
        VE::Reflection::Replace(registry, entity, loaded);
    }
    return true;
}

// Again until none can be added: a component may need another one of the same entity, which comes later in the file.
void LoadComponents(entt::registry& registry, const FileEntity& entity, const NumberedEntities& entities) {
    auto components{FindTypes(entity)};
    const auto load{[&](const FileComponent& component) { return LoadComponent(registry, entities.at(entity.Number), component, entities); }};
    while (std::erase_if(components, load) > 0) {}
    for (const auto& component : components) {
        Log::Warning("The component {} of the entity {} is not loaded: it cannot be with the others", component.Type.name(), entity.Number);
    }
}

}

namespace VE::Serialization {

std::expected<std::vector<entt::entity>, std::string> ReadScene(entt::registry& registry, std::string text) {
    const auto document{Parse(std::move(text))};
    if (!document) {
        return std::unexpected{document.error()};
    }
    const auto fileEntities{ReadEntities(yyjson_doc_get_root(document->get()))};
    if (!fileEntities) {
        return std::unexpected{fileEntities.error()};
    }
    // All of them before any component, which may refer to an entity that comes later.
    std::vector<entt::entity> added(fileEntities->size());
    registry.create(added.begin(), added.end());
    NumberedEntities entities{};
    entities.reserve(added.size());
    for (const auto& [entity, addedEntity] : std::views::zip(*fileEntities, added)) {
        entities.emplace(entity.Number, addedEntity);
    }
    LoadSettings(registry, yyjson_obj_get(yyjson_doc_get_root(document->get()), SceneFormat::SettingsKey), entities);
    for (const auto& entity : *fileEntities) {
        LoadComponents(registry, entity, entities);
    }
    return added;
}

}
