#pragma once

#include <cstdint>

/**
 * @brief What the editor needs to know of a component and of its fields, written next to them as annotations.
 *
 * The texts are arrays of characters, which a string literal initializes, and must fit in them. See Docs/Reflection.md.
 */
namespace VE::Reflection {

/** @brief How the editor shows a field of a registered component, and the values it lets the user give it. */
struct FieldInfo {
    /** @brief Shown instead of the name of the field. Empty: the name, as words ("HalfSize": "Half size"). */
    char Label[64]{};
    /** @brief What the field is for, shown when the pointer rests on it. Empty: nothing. */
    char Tooltip[256]{};
    /** @brief How much the value changes for each pixel the mouse drags it. */
    float Speed{0.05f};
    /** @brief Smallest value the user can give. Min and Max both 0: no limits. Not negative for an unsigned field. */
    float Min{};
    /** @brief Largest value the user can give. */
    float Max{};
    /** @brief printf format of a floating point value, with its unit: "%.3f kg". */
    char Format[24]{"%.3f"};
    /** @brief Letters of the axes along which the two coordinates of a glm::vec2 or glm::uvec2 lie, as "XZ". */
    char Axes[4]{"XY"};
    /** @brief Title of the group the field is shown in, below the fields without one. Empty: no group. The fields of a
     *  group are declared one after the other. */
    char Group[32]{};
    /** @brief True for a glm::vec3 that is a color, red, green and blue from 0 to 1. */
    bool IsColor{};
};

/** @brief What a component is for, which the editor shows with an icon and a color. */
enum class ComponentCategory : uint8_t {
    General,
    Physics,
    Light,
};

/** @brief How the editor shows a registered component. */
struct ComponentInfo {
    /** @brief Shown instead of the name of the type. Empty: the name, as words ("PointLight": "Point Light"). */
    char Label[64]{};
    /** @brief What the component is for. */
    ComponentCategory Category{ComponentCategory::General};
    /** @brief What the component does, shown above its fields. Empty: nothing. */
    char Description[256]{};
    /** @brief True for a component that the inspector neither shows nor offers to add, because the editor shows it in its
     *  own way. It is still saved with the scene. */
    bool IsHiddenInInspector{};
};

}

// The tools that cannot read the reflection of C++26 yet (clang-tidy, with Clang 22) see no annotation. To be replaced by
// the annotations themselves when they can.
#if defined(__cpp_impl_reflection)
/**
 * @brief Annotates a field with a VE::Reflection::FieldInfo, given by its designated initializers:
 * `VE_FIELD(.Min = 0.01f, .Format = "%.2f m") float Length{1.f};`
 */
#define VE_FIELD(...) [[=::VE::Reflection::FieldInfo{__VA_ARGS__}]]
/**
 * @brief Annotates a component with a VE::Reflection::ComponentInfo, given by its designated initializers, between
 * `struct` and its name: `struct VE_COMPONENT(.Category = VE::Reflection::ComponentCategory::Physics) Rope {`
 */
#define VE_COMPONENT(...) [[=::VE::Reflection::ComponentInfo{__VA_ARGS__}]]
/** @brief Annotates a field with a VE::Reflection::FieldInfo that is a constant, shared by fields of several components. */
#define VE_FIELD_AS(info) [[=info]]
#else
#define VE_FIELD(...)
#define VE_COMPONENT(...)
#define VE_FIELD_AS(info)
#endif
