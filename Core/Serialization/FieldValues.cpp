#include "FieldValues.h"

#include "Core/Log.h"
#include "Core/Reflection/FieldLimits.h"
#include "Math/Math.h"

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtc/type_ptr.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <concepts>
#include <cstddef>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>

namespace {

using VE::Reflection::FieldLimits;
using VE::Serialization::EntityNumbers;
using VE::Serialization::NumberedEntities;

template<typename... Types>
struct TypeList {};

// The types of the fields that are one value of JSON, each with a ToJson() and a FromJson(). An enum, an entity and a registered
// type are apart: they need more than the value.
using PlainTypes = TypeList<bool, float, uint32_t, int32_t, glm::vec2, glm::vec3, glm::vec4, glm::uvec2, glm::uvec3, glm::quat, std::string>;

template<typename T>
concept Number = std::same_as<T, float> || std::same_as<T, uint32_t>;

#pragma region Writing

yyjson_mut_val* ToJson(yyjson_mut_doc* const document, const bool value) {
    return yyjson_mut_bool(document, value);
}

yyjson_mut_val* ToJson(yyjson_mut_doc* const document, const uint32_t value) {
    return yyjson_mut_uint(document, value);
}

yyjson_mut_val* ToJson(yyjson_mut_doc* const document, const int32_t value) {
    return yyjson_mut_sint(document, value);
}

yyjson_mut_val* ToJson(yyjson_mut_doc* const document, const float value) {
    return std::isfinite(value) ? yyjson_mut_float(document, value) : nullptr;
}

yyjson_mut_val* ToJson(yyjson_mut_doc* const document, const std::string& value) {
    return yyjson_mut_strncpy(document, value.data(), value.size());
}

// On one line, where the library would give each number a line of its own.
template<Number T>
yyjson_mut_val* ToJson(yyjson_mut_doc* const document, const std::span<const T> numbers) {
    std::string text{"["};
    for (const T number : numbers) {
        const auto* const json{ToJson(document, number)};
        // Longer than any number, as the library asks.
        std::array<char, 40> digits{};
        char* const end{json != nullptr ? yyjson_mut_write_number(json, digits.data()) : nullptr};
        if (end == nullptr) {
            return nullptr;
        }
        text.append(text.size() > 1 ? ", " : "").append(digits.data(), end);
    }
    text += ']';
    return yyjson_mut_rawncpy(document, text.data(), text.size());
}

template<glm::length_t Size, Number T>
yyjson_mut_val* ToJson(yyjson_mut_doc* const document, const glm::vec<Size, T>& vector) {
    return ToJson(document, std::span<const T>{glm::value_ptr(vector), static_cast<std::size_t>(Size)});
}

yyjson_mut_val* ToJson(yyjson_mut_doc* const document, const glm::quat rotation) {
    return ToJson(document, glm::vec4{rotation.x, rotation.y, rotation.z, rotation.w});
}

// False when the value is of another type.
template<typename T>
bool WriteAs(yyjson_mut_doc* const document, const entt::meta_any& value, yyjson_mut_val*& json) {
    const auto* const typed{value.try_cast<T>()};
    if (typed != nullptr) {
        json = ToJson(document, *typed);
    }
    return typed != nullptr;
}

template<typename... Types>
yyjson_mut_val* WritePlain(yyjson_mut_doc* const document, const entt::meta_any& value, TypeList<Types...>) {
    yyjson_mut_val* json{};
    static_cast<void>((WriteAs<Types>(document, value, json) || ...));
    return json;
}

// The name of the constant, which outlives the document.
yyjson_mut_val* WriteEnum(yyjson_mut_doc* const document, const entt::meta_any& value) {
    for (auto&& [_, constant] : value.type().data()) {
        if (constant.get({}) == value) {
            return yyjson_mut_strn(document, constant.name().data(), constant.name().size());
        }
    }
    return nullptr;
}

yyjson_mut_val* WriteEntity(yyjson_mut_doc* const document, const entt::entity entity, const EntityNumbers& numbers) {
    if (entity == entt::null) {
        return yyjson_mut_null(document);
    }
    const auto number{numbers.find(entity)};
    return number != numbers.end() ? yyjson_mut_uint(document, number->second) : nullptr;
}

// Null when the value has no way to be written.
yyjson_mut_val* WriteValue(yyjson_mut_doc* const document, const entt::meta_any& value, const EntityNumbers& numbers) {
    if (const auto* const entity{value.try_cast<entt::entity>()}) {
        return WriteEntity(document, *entity, numbers);
    }
    if (value.type().is_enum()) {
        return WriteEnum(document, value);
    }
    if (auto* const plain{WritePlain(document, value, PlainTypes{})}) {
        return plain;
    }
    const bool isDescribed{value.type().data().begin() != value.type().data().end()};
    return isDescribed ? VE::Serialization::WriteFields(document, value, numbers) : nullptr;
}

#pragma endregion

#pragma region Reading

bool FromJson(yyjson_val* const json, bool& value) {
    value = yyjson_get_bool(json);
    return yyjson_is_bool(json);
}

bool FromJson(yyjson_val* const json, uint32_t& value) {
    value = static_cast<uint32_t>(yyjson_get_uint(json));
    return yyjson_is_uint(json) && yyjson_get_uint(json) <= std::numeric_limits<uint32_t>::max();
}

bool FromJson(yyjson_val* const json, int32_t& value) {
    value = static_cast<int32_t>(yyjson_get_sint(json));
    return yyjson_is_int(json) && std::in_range<int32_t>(yyjson_get_sint(json));
}

bool FromJson(yyjson_val* const json, float& value) {
    value = static_cast<float>(yyjson_get_num(json));
    return yyjson_is_num(json) && std::isfinite(value);
}

bool FromJson(yyjson_val* const json, std::string& value) {
    if (!yyjson_is_str(json)) {
        return false;
    }
    value.assign(yyjson_get_str(json), yyjson_get_len(json));
    return true;
}

template<glm::length_t Size, Number T>
bool FromJson(yyjson_val* const json, glm::vec<Size, T>& vector) {
    if (yyjson_arr_size(json) != static_cast<std::size_t>(Size)) {
        return false;
    }
    for (glm::length_t i{0}; i < Size; ++i) {
        if (!FromJson(yyjson_arr_get(json, static_cast<std::size_t>(i)), vector[i])) {
            return false;
        }
    }
    return true;
}

// A rotation: written by hand, it may not have a length of 1. One that has it stays the same to the last bit.
bool FromJson(yyjson_val* const json, glm::quat& rotation) {
    glm::vec4 numbers{};
    if (!FromJson(json, numbers) || !(glm::length(numbers) > 0.f)) {
        return false;
    }
    if (!Math::IsNearlyEqual(glm::length(numbers), 1.f)) {
        numbers = glm::normalize(numbers);
    }
    rotation = glm::quat::wxyz(numbers.w, numbers.x, numbers.y, numbers.z);
    return true;
}

// False when the value is of another type.
template<typename T>
bool ReadAs(yyjson_val* const json, entt::meta_any& value, bool& isRead) {
    auto* const typed{value.try_cast<T>()};
    if (typed != nullptr) {
        isRead = FromJson(json, *typed);
    }
    return typed != nullptr;
}

template<typename... Types>
bool ReadPlain(yyjson_val* const json, entt::meta_any& value, TypeList<Types...>) {
    bool isRead{false};
    static_cast<void>((ReadAs<Types>(json, value, isRead) || ...));
    return isRead;
}

bool ReadEnum(yyjson_val* const json, entt::meta_any& value) {
    const entt::meta_data constant{yyjson_is_str(json) ? value.type().data(entt::hashed_string::value(yyjson_get_str(json), yyjson_get_len(json))) : entt::meta_data{}};
    if (!constant) {
        return false;
    }
    value = constant.get({});
    return true;
}

bool ReadEntity(yyjson_val* const json, entt::entity& entity, const NumberedEntities& entities) {
    if (yyjson_is_null(json)) {
        entity = entt::null;
        return true;
    }
    uint32_t number{};
    const auto found{FromJson(json, number) ? entities.find(number) : entities.end()};
    if (found == entities.end()) {
        return false;
    }
    entity = found->second;
    return true;
}

// False when the JSON is not a value of that type: what the value is then does not matter.
bool ReadValue(yyjson_val* const json, entt::meta_any& value, const NumberedEntities& entities) {
    if (auto* const entity{value.try_cast<entt::entity>()}) {
        return ReadEntity(json, *entity, entities);
    }
    if (value.type().is_enum()) {
        return ReadEnum(json, value);
    }
    if (yyjson_is_obj(json) && value.type().data().begin() != value.type().data().end()) {
        VE::Serialization::ReadFields(json, value, entities);
        return true;
    }
    return ReadPlain(json, value, PlainTypes{});
}

template<Number T>
bool Clamp(T& number, const FieldLimits& limits) {
    const T clamped{std::clamp(number, static_cast<T>(limits.Min), static_cast<T>(limits.Max))};
    // Exact: a number inside the limits is not computed again.
    return std::exchange(number, clamped) != clamped;
}

template<glm::length_t Size, Number T>
bool Clamp(glm::vec<Size, T>& vector, const FieldLimits& limits) {
    bool isChanged{false};
    for (glm::length_t i{0}; i < Size; ++i) {
        isChanged |= Clamp(vector[i], limits);
    }
    return isChanged;
}

template<typename... Types>
bool ClampAny(entt::meta_any& value, const FieldLimits& limits, TypeList<Types...>) {
    const auto clampAs{[&]<typename T>(T* const typed) { return typed != nullptr && Clamp(*typed, limits); }};
    return (clampAs(value.try_cast<Types>()) || ...);
}

// The limits that the inspector keeps, so that a file written by hand cannot ask for a rope of no segments. Once all the fields
// are there: a limit may be the value of another one.
void KeepInsideLimits(entt::meta_any& object) {
    const entt::meta_type type{object.type()};
    for (auto&& [_, field] : type.data()) {
        const auto limits{field.is_const() ? std::nullopt : VE::Reflection::FindLimits(field, object)};
        if (!limits) {
            continue;
        }
        entt::meta_any value{field.get(object)};
        if (ClampAny(value, *limits, TypeList<float, uint32_t, glm::vec2, glm::vec3, glm::uvec2, glm::uvec3>{})) {
            Log::Warning("{}.{} was out of its limits in the file", type.name(), field.name());
            field.set(object, value);
        }
    }
}

#pragma endregion

}

namespace VE::Serialization {

yyjson_mut_val* WriteFields(yyjson_mut_doc* const document, const entt::meta_any& object, const EntityNumbers& numbers) {
    auto* const json{yyjson_mut_obj(document)};
    const entt::meta_type type{object.type()};
    for (auto&& [_, field] : type.data()) {
        if (field.is_const()) {
            continue;
        }
        if (auto* const value{WriteValue(document, field.get(object), numbers)}) {
            yyjson_mut_obj_add(json, yyjson_mut_strn(document, field.name().data(), field.name().size()), value);
        } else {
            Log::Warning("{}.{} is not saved: its value cannot be written", type.name(), field.name());
        }
    }
    return json;
}

void ReadFields(yyjson_val* const json, entt::meta_any& object, const NumberedEntities& entities) {
    const entt::meta_type type{object.type()};
    yyjson_obj_iter members{yyjson_obj_iter_with(json)};
    while (auto* const key{yyjson_obj_iter_next(&members)}) {
        const std::string_view name{yyjson_get_str(key), yyjson_get_len(key)};
        const entt::meta_data field{type.data(entt::hashed_string::value(name.data(), name.size()))};
        if (!field || field.is_const()) {
            Log::Warning("{} has no field {} to load", type.name(), name);
            continue;
        }
        entt::meta_any value{field.get(object)};
        if (!ReadValue(yyjson_obj_iter_get_val(key), value, entities)) {
            Log::Warning("{}.{} is not loaded: the file does not have a value of its type", type.name(), name);
            continue;
        }
        field.set(object, value);
    }
    KeepInsideLimits(object);
}

}
