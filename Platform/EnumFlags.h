#pragma once

#include <type_traits>
#include <utility>

namespace VE {

/// @brief True for an enum whose values are bits: they are put together with | and asked for with HasAny().
template<typename Enum>
constexpr bool IsFlags{false};

template<typename Enum>
concept Flags = std::is_enum_v<Enum> && IsFlags<Enum>;

/// @brief Whether value has at least one of the flags in wanted.
template<Flags Enum>
[[nodiscard]] constexpr bool HasAny(Enum value, Enum wanted);

}

template<VE::Flags Enum>
[[nodiscard]] constexpr Enum operator|(const Enum first, const Enum second) {
    return static_cast<Enum>(std::to_underlying(first) | std::to_underlying(second));
}

template<VE::Flags Enum>
constexpr bool VE::HasAny(const Enum value, const Enum wanted) {
    return (std::to_underlying(value) & std::to_underlying(wanted)) != 0;
}
