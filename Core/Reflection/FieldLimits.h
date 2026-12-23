#pragma once

#include <entt/entt.hpp>

#include <optional>

namespace VE::Reflection {

/**
 * \brief The smallest and the largest value that a field can have.
 */
struct FieldLimits {
    float Min{};
    float Max{};
};

/**
 * \brief How far a field stays from the one that it is below or above of, in the unit of the two.
 */
inline constexpr float LimitGap{0.01f};

/**
 * \brief Finds between which values a field can be now, as its FieldInfo says: its own limits, and the value of the
 *  field that it stays below or above of.
 * \param field The field.
 * \param object The object that has the field.
 * \return The limits, of which the first is never more than the second. Nothing when the field has none.
 */
[[nodiscard]] std::optional<FieldLimits> FindLimits(entt::meta_data field, const entt::meta_any& object);

}
