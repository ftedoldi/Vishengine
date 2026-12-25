#pragma once

#include "Core/Reflection/Annotations.h"

#include <entt/entt.hpp>

#include <algorithm>
#include <cstddef>
#include <ranges>
#include <string>
#include <string_view>
#include <type_traits>

#if defined(__cpp_impl_reflection)
#include <meta>

/**
 * \brief Reads the types while the program is compiled, with the reflection of C++26, and writes what it finds in the
 *  descriptions that are used at run time. The tools that cannot read the reflection yet do not see it.
 */
namespace VE::Reflection::TypeReader {

/**
 * \brief Writes the name of a type or of a field in words.
 * \param name The name, as "HalfExtents".
 * \param areWordsCapitalized Whether each word keeps its capital: "Half Extents" instead of "Half extents".
 * \return The words.
 */
consteval std::string ToWords(std::string_view name, bool areWordsCapitalized);

/**
 * \brief Copies a text in an array of characters. One that is too long is an error of the compiler.
 * \tparam Size How many characters the array has.
 * \param text The array, full of zeros.
 * \param value The text.
 */
template<std::size_t Size>
consteval void CopyText(char (&text)[Size], std::string_view value);

/**
 * \brief Finds an annotation of a type or of a field.
 * \tparam Info The type of the annotation.
 * \param annotated The type or the field.
 * \return The annotation, or the default when there is none.
 */
template<typename Info>
consteval Info FindAnnotation(std::meta::info annotated);

/**
 * \brief Finds what the editor needs to know of a field.
 * \param field The field.
 * \return What the field is annotated with, or the default. The label is never empty.
 */
consteval FieldInfo ReadFieldInfo(std::meta::info field);

/**
 * \brief Finds what the editor needs to know of a component.
 * \param type The type of the component.
 * \return What the type is annotated with, or the default. The label is never empty.
 */
consteval ComponentInfo ReadComponentInfo(std::meta::info type);

/**
 * \brief Tells whether a name that an annotation gives is the one of a field.
 * \param type The type that has the fields.
 * \param name The name, empty for none.
 * \return True for no name, and for the name of a public field that is a float.
 */
consteval bool IsNoneOrAFloat(std::meta::info type, std::string_view name);

/**
 * \brief Gives the name of a type, for the descriptions, which keep the pointer.
 * \tparam T The type.
 * \return The name, which lives as long as the program and ends with a zero.
 */
template<typename T>
consteval const char* NameOf();

/**
 * \brief Describes an enum: its name and its values, in the order they are declared.
 * \tparam Enum The type of the enum.
 */
template<typename Enum>
    requires std::is_enum_v<Enum>
void DescribeEnum();

/**
 * \brief Reads a field of an object, for a description that can only be read.
 * \tparam T The type of the object.
 * \tparam Field The field.
 * \param object The object.
 * \return The field, valid as long as the object.
 */
template<typename T, std::meta::info Field>
[[nodiscard]] const auto& ReadField(const T& object);

/**
 * \brief Describes the public fields of a type, in the order they are declared, and the enums that they are of.
 * \tparam T The type.
 * \param factory What the fields are added to.
 */
template<typename T>
void DescribeFields(entt::meta_factory<T>& factory);

}

consteval std::string VE::Reflection::TypeReader::ToWords(const std::string_view name, const bool areWordsCapitalized) {
    std::string words{};
    for (const auto [index, letter] : std::views::enumerate(name)) {
        const bool startsAWord{index > 0 && letter >= 'A' && letter <= 'Z' && name[index - 1] >= 'a' && name[index - 1] <= 'z'};
        if (startsAWord) {
            words += ' ';
        }
        words += startsAWord && !areWordsCapitalized ? static_cast<char>(letter - 'A' + 'a') : letter;
    }
    return words;
}

template<std::size_t Size>
consteval void VE::Reflection::TypeReader::CopyText(char (&text)[Size], const std::string_view value) {
    std::ranges::copy(value, text);
}

template<typename Info>
consteval Info VE::Reflection::TypeReader::FindAnnotation(const std::meta::info annotated) {
    const auto annotations{std::meta::annotations_of_with_type(annotated, ^^Info)};
    return annotations.empty() ? Info{} : std::meta::extract<Info>(annotations.front());
}

consteval VE::Reflection::FieldInfo VE::Reflection::TypeReader::ReadFieldInfo(const std::meta::info field) {
    FieldInfo info{FindAnnotation<FieldInfo>(field)};
    if (info.Label[0] == '\0') {
        CopyText(info.Label, ToWords(std::meta::identifier_of(field), false));
    }
    return info;
}

consteval VE::Reflection::ComponentInfo VE::Reflection::TypeReader::ReadComponentInfo(const std::meta::info type) {
    ComponentInfo info{FindAnnotation<ComponentInfo>(type)};
    if (info.Label[0] == '\0') {
        CopyText(info.Label, ToWords(std::meta::identifier_of(type), true));
    }
    return info;
}

consteval bool VE::Reflection::TypeReader::IsNoneOrAFloat(const std::meta::info type, const std::string_view name) {
    const auto fields{std::meta::nonstatic_data_members_of(type, std::meta::access_context::unprivileged())};
    return name.empty() || std::ranges::any_of(fields, [name](const std::meta::info field) {
        return std::meta::identifier_of(field) == name && std::meta::type_of(field) == ^^float;
    });
}

template<typename T>
consteval const char* VE::Reflection::TypeReader::NameOf() {
    return std::define_static_string(std::meta::identifier_of(^^T));
}

template<typename Enum>
    requires std::is_enum_v<Enum>
void VE::Reflection::TypeReader::DescribeEnum() {
    entt::meta_factory<Enum> factory{};
    factory.type(NameOf<Enum>());
    template for (constexpr std::meta::info enumerator : std::define_static_array(std::meta::enumerators_of(^^Enum))) {
        factory.template data<([:enumerator:])>(std::define_static_string(std::meta::identifier_of(enumerator)));
    }
}

template<typename T, std::meta::info Field>
const auto& VE::Reflection::TypeReader::ReadField(const T& object) {
    return object.[:Field:];
}

template<typename T>
void VE::Reflection::TypeReader::DescribeFields(entt::meta_factory<T>& factory) {
    constexpr auto access{std::meta::access_context::unprivileged()};
    template for (constexpr std::meta::info field : std::define_static_array(std::meta::nonstatic_data_members_of(^^T, access))) {
        constexpr FieldInfo info{ReadFieldInfo(field)};
        static_assert(IsNoneOrAFloat(^^T, info.Below) && IsNoneOrAFloat(^^T, info.Above), "Below and Above name a field that is not there, or is not a float");
        constexpr const char* name{std::define_static_string(std::meta::identifier_of(field))};
        if constexpr (info.IsDerived) {
            factory.template data<nullptr, &ReadField<T, field>>(name);
        } else {
            factory.template data<&[:field:]>(name);
        }
        factory.template custom<FieldInfo>(info);
        using Field = [:std::meta::type_of(field):];
        if constexpr (std::is_enum_v<Field>) {
            DescribeEnum<Field>();
        }
    }
}

#elif !defined(__clang__)
#error "The reflection of C++26 is needed: GCC 16 or newer, with -std=c++26 -freflection"
#endif
