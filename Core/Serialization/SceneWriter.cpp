#include "SceneWriter.h"

#include "Components/NotSavedTag.h"
#include "Components/Relationship.h"
#include "Core/Reflection/Reflection.h"
#include "Core/Serialization/FieldValues.h"
#include "Core/Serialization/SceneFormat.h"

#include <yyjson.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iterator>
#include <memory>
#include <span>
#include <type_traits>
#include <vector>

namespace {

using VE::Serialization::EntityNumbers;

using Document = std::unique_ptr<yyjson_mut_doc, std::integral_constant<decltype(&yyjson_mut_doc_free), &yyjson_mut_doc_free>>;

struct FreeText {
    void operator()(char* const text) const { std::free(text); }
};

// A type of component that is saved, and the entities that have it.
struct Pool {
    entt::meta_type Type{};
    const entt::registry::common_type* Components{};
};

// The types that were registered with a function, by name: EnTT keeps them in an order that changes as types are added.
std::vector<entt::meta_type> CollectTypesWith(const entt::id_type function) {
    std::vector<entt::meta_type> types{};
    for (auto&& [_, type] : entt::resolve()) {
        if (type.func(function)) {
            types.push_back(type);
        }
    }
    std::ranges::sort(types, {}, [](const entt::meta_type& type) { return type.name(); });
    return types;
}

std::vector<Pool> CollectPools(const entt::registry& registry) {
    std::vector<Pool> pools{};
    for (const auto& type : CollectTypesWith(VE::Reflection::ReplaceId)) {
        if (const auto* const components{registry.storage(type.info().hash())}) {
            pools.push_back({.Type = type, .Components = components});
        }
    }
    return pools;
}

bool HasParent(const entt::registry& registry, const entt::entity entity) {
    const auto* const relationship{registry.try_get<const Relationship>(entity)};
    return relationship != nullptr && registry.valid(relationship->Parent);
}

void AppendSubtree(const entt::registry& registry, const entt::entity entity, std::vector<entt::entity>& entities) {
    // It may have been destroyed on its own.
    if (!registry.valid(entity) || registry.all_of<NotSavedTag>(entity)) {
        return;
    }
    entities.push_back(entity);
    if (const auto* const relationship{registry.try_get<const Relationship>(entity)}) {
        for (const auto child : relationship->Children) {
            AppendSubtree(registry, child, entities);
        }
    }
}

// The ones that have something to save, in the order of the hierarchy: a file that is read and written again stays the same.
std::vector<entt::entity> CollectEntities(const entt::registry& registry, const std::span<const Pool> pools) {
    std::vector<entt::entity> roots{};
    for (const auto& pool : pools) {
        std::ranges::copy_if(*pool.Components, std::back_inserter(roots), [&registry](const entt::entity entity) { return !HasParent(registry, entity); });
    }
    std::ranges::sort(roots, {}, [](const entt::entity entity) { return entt::to_entity(entity); });
    const auto duplicates{std::ranges::unique(roots)};
    roots.erase(duplicates.begin(), duplicates.end());

    std::vector<entt::entity> entities{};
    entities.reserve(roots.size());
    for (const auto root : roots) {
        AppendSubtree(registry, root, entities);
    }
    return entities;
}

void AddFields(yyjson_mut_doc* const document, yyjson_mut_val* const json, const entt::meta_any& object, const EntityNumbers& numbers) {
    const auto name{object.type().name()};
    yyjson_mut_obj_add(json, yyjson_mut_strn(document, name.data(), name.size()), VE::Serialization::WriteFields(document, object, numbers));
}

yyjson_mut_val* WriteSettings(yyjson_mut_doc* const document, const entt::registry& registry, const EntityNumbers& numbers) {
    auto* const json{yyjson_mut_obj(document)};
    for (const auto& type : CollectTypesWith(VE::Reflection::FindSettingsId)) {
        // A pointer to them, null when the scene has none.
        const entt::meta_any found{type.invoke(VE::Reflection::FindSettingsId, {}, entt::forward_as_meta(registry))};
        if (const entt::meta_any settings{*found}) {
            AddFields(document, json, settings, numbers);
        }
    }
    return json;
}

yyjson_mut_val* WriteComponents(yyjson_mut_doc* const document, const entt::entity entity, const std::span<const Pool> pools, const EntityNumbers& numbers) {
    auto* const json{yyjson_mut_obj(document)};
    for (const auto& [type, components] : pools) {
        if (components->contains(entity)) {
            AddFields(document, json, type.from_void(components->value(entity)), numbers);
        }
    }
    return json;
}

}

namespace VE::Serialization {

std::vector<entt::entity> CollectSceneEntities(const entt::registry& registry) {
    return CollectEntities(registry, CollectPools(registry));
}

std::expected<std::string, std::string> WriteScene(const entt::registry& registry) {
    const auto pools{CollectPools(registry)};
    const auto entities{CollectEntities(registry, pools)};
    EntityNumbers numbers{};
    numbers.reserve(entities.size());
    for (const auto entity : entities) {
        numbers.emplace(entity, static_cast<uint32_t>(numbers.size()));
    }

    const Document document{yyjson_mut_doc_new(nullptr)};
    auto* const root{yyjson_mut_obj(document.get())};
    yyjson_mut_doc_set_root(document.get(), root);
    yyjson_mut_obj_add_uint(document.get(), root, SceneFormat::VersionKey, SceneFormat::Version);
    if (auto* const settings{WriteSettings(document.get(), registry, numbers)}; yyjson_mut_obj_size(settings) > 0) {
        yyjson_mut_obj_add_val(document.get(), root, SceneFormat::SettingsKey, settings);
    }
    auto* const list{yyjson_mut_obj_add_arr(document.get(), root, SceneFormat::EntitiesKey)};
    for (const auto entity : entities) {
        auto* const json{yyjson_mut_arr_add_obj(document.get(), list)};
        yyjson_mut_obj_add_uint(document.get(), json, SceneFormat::NumberKey, numbers.at(entity));
        yyjson_mut_obj_add_val(document.get(), json, SceneFormat::ComponentsKey, WriteComponents(document.get(), entity, pools, numbers));
    }

    // A name that is not valid Unicode, which a model may have, does not keep a scene from being saved.
    constexpr auto flags{YYJSON_WRITE_PRETTY | YYJSON_WRITE_NEWLINE_AT_END | YYJSON_WRITE_ALLOW_INVALID_UNICODE};
    std::size_t length{0};
    yyjson_write_err error{};
    const std::unique_ptr<char, FreeText> text{yyjson_mut_write_opts(document.get(), flags, nullptr, &length, &error)};
    if (!text) {
        return std::unexpected{std::string{error.msg}};
    }
    return std::string{text.get(), length};
}

}
