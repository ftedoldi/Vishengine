#include "FieldLimits.h"

#include "Core/Reflection/Annotations.h"

#include <algorithm>
#include <limits>

namespace {

// Nothing when the annotation names no field.
std::optional<float> ReadOther(const entt::meta_any& object, const char* const name) {
    const entt::meta_data field{name[0] != '\0' ? object.type().data(entt::hashed_string::value(name)) : entt::meta_data{}};
    const entt::meta_any value{field ? field.get(object) : entt::meta_any{}};
    const auto* const number{value.try_cast<float>()};
    return number != nullptr ? std::optional{*number} : std::nullopt;
}

}

namespace VE::Reflection {

std::optional<FieldLimits> FindLimits(const entt::meta_data field, const entt::meta_any& object) {
    const auto* const info{static_cast<const FieldInfo*>(field.custom())};
    if (info == nullptr) {
        return std::nullopt;
    }
    const auto upper{ReadOther(object, info->Below)};
    const auto lower{ReadOther(object, info->Above)};
    // An exact 0 is what was assigned to mean "no limits".
    const bool hasOwn{info->Min != 0.f || info->Max != 0.f};
    if (!hasOwn && !upper && !lower) {
        return std::nullopt;
    }
    constexpr FieldLimits all{.Min = std::numeric_limits<float>::lowest(), .Max = std::numeric_limits<float>::max()};
    FieldLimits limits{hasOwn ? FieldLimits{.Min = info->Min, .Max = info->Max} : all};
    if (lower) {
        limits.Min = std::max(limits.Min, *lower + LimitGap);
        limits.Max = std::max(limits.Max, limits.Min);
    }
    if (upper) {
        limits.Max = std::max(limits.Min, std::min(limits.Max, *upper - LimitGap));
    }
    return limits;
}

}
