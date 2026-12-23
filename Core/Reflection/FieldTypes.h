#pragma once

#include <entt/entt.hpp>
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include <concepts>
#include <cstdint>
#include <string>
#include <type_traits>

namespace VE::Reflection {

/**
 * \brief A list of types, for what is done once for each of them.
 * \tparam Types The types.
 */
template<typename... Types>
struct TypeList {};

/**
 * \brief The types of the fields that are one value. Who saves the fields and who shows them go through this list, so
 *  that one that can be saved can be edited too. An enum, an entity and a registered struct can be fields as well.
 */
using PlainFieldTypes = TypeList<bool, float, uint32_t, int32_t, glm::vec2, glm::vec3, glm::vec4, glm::uvec2, glm::uvec3, glm::quat, std::string>;

/**
 * \brief Calls a function with a value, as the type that it is of, when that is one of PlainFieldTypes.
 * \tparam Any entt::meta_any, or a constant one: then the function cannot change the value.
 * \tparam Visitor A callable that takes a reference to a value of any of the types. One that it cannot take does not
 *  compile.
 * \param value The value.
 * \param visitor What is called, once at most.
 * \return Whether the value is of one of the types.
 */
template<typename Any, std::invocable<float&> Visitor>
    requires std::same_as<std::remove_const_t<Any>, entt::meta_any>
bool VisitPlainValue(Any& value, Visitor visitor);

}

template<typename Any, std::invocable<float&> Visitor>
    requires std::same_as<std::remove_const_t<Any>, entt::meta_any>
bool VE::Reflection::VisitPlainValue(Any& value, Visitor visitor) {
    const auto visitAs{[&](auto* const typed) {
        if (typed != nullptr) {
            visitor(*typed);
        }
        return typed != nullptr;
    }};
    return [&]<typename... Types>(TypeList<Types...>) { return (visitAs(value.template try_cast<Types>()) || ...); }(PlainFieldTypes{});
}
