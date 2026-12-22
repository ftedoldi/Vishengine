#pragma once

#include <type_traits>
#include <utility>

namespace VE {

/**
 * \brief Whether the values of an enum are bits that can be put together. False until it is specialized for the enum.
 * \tparam Enum The type of the enum.
 */
template<typename Enum>
constexpr bool IsFlags{false};

/**
 * \brief An enum whose values are bits that can be put together.
 * \tparam Enum The type of the enum.
 */
template<typename Enum>
concept Flags = std::is_enum_v<Enum> && IsFlags<Enum>;

/**
 * \brief Tells whether a value has at least one of some flags.
 * \tparam Enum The type of the flags.
 * \param value The flags to look in.
 * \param wanted The flags to look for.
 * \return Whether at least one of the wanted flags is in the value.
 */
template<Flags Enum>
[[nodiscard]] constexpr bool HasAny(Enum value, Enum wanted);

}

/**
 * \brief Puts flags together.
 * \tparam Enum The type of the flags.
 * \param first Some flags.
 * \param second Some other flags.
 * \return The flags that are in the first or in the second.
 */
template<VE::Flags Enum>
[[nodiscard]] constexpr Enum operator|(const Enum first, const Enum second) {
    return static_cast<Enum>(std::to_underlying(first) | std::to_underlying(second));
}

template<VE::Flags Enum>
constexpr bool VE::HasAny(const Enum value, const Enum wanted) {
    return (std::to_underlying(value) & std::to_underlying(wanted)) != 0;
}
