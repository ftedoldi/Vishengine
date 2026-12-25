#pragma once

#include <algorithm>
#include <cstdint>
#include <string_view>

/**
 * \brief What the editor needs to know of a component and of its fields, written next to them. The texts are string
 *  literals, and must fit in their arrays. See Docs/Reflection.md.
 */
namespace VE::Reflection {

/**
 * \brief How the editor shows a field of a registered component, and which values it accepts.
 */
struct FieldInfo {
    /**
     * \brief Shown instead of the name of the field. Empty: the name in words, "Half extents" for HalfExtents.
     */
    char Label[64]{};

    /**
     * \brief What the field is for, shown when the cursor is on it. Empty: nothing.
     */
    char Tooltip[256]{};

    /**
     * \brief How much the value changes for each pixel that the mouse is dragged.
     */
    float Speed{0.05f};

    /**
     * \brief The smallest value that can be chosen, not negative for an unsigned field. There are no limits when this
     *  and Max are 0.
     */
    float Min{};

    /**
     * \brief The largest value that can be chosen.
     */
    float Max{};

    /**
     * \brief The name of a field of the same type that this one stays less than, both of them a float. Empty: none. The
     *  other says the same with Above.
     */
    char Below[32]{};

    /**
     * \brief The name of a field of the same type that this one stays more than. Empty: none.
     */
    char Above[32]{};

    /**
     * \brief How a number is written, as for printf, with its unit: "%.3f kg".
     */
    char Format[24]{"%.3f"};

    /**
     * \brief The letters of the axes that two numbers lie along, as "XZ".
     */
    char Axes[4]{"XY"};

    /**
     * \brief The title of the group of the field, shown below the fields without one. Empty: no group. The fields of a
     *  group are declared one after the other.
     */
    char Group[32]{};

    /**
     * \brief The name that the field had before, which the scene files that were saved then still have. Empty: none.
     */
    char FormerName[32]{};

    /**
     * \brief Whether three numbers are a color, red, green and blue from 0 to 1.
     */
    bool IsColor{};

    /**
     * \brief Whether the engine finds the value from something else. It can be read, not changed, and is not saved.
     */
    bool IsDerived{};
};

/**
 * \brief Adds the name that a field had before to a description that several fields have.
 * \param info The description.
 * \param formerName The name, less than 32 letters.
 * \return The description with the name.
 */
consteval FieldInfo WithFormerName(FieldInfo info, const std::string_view formerName) {
    std::ranges::copy(formerName, info.FormerName);
    return info;
}

/**
 * \brief What a component is for, which the editor shows with an icon and a color.
 */
enum class ComponentCategory : uint8_t {
    General,
    Physics,
    Light,
    DirectionalLight,
    Camera,
};

/**
 * \brief How the editor shows a registered component, or the registered settings of the scene.
 */
struct ComponentInfo {
    /**
     * \brief Shown instead of the name of the type. Empty: the name in words, "Point Light" for PointLight.
     */
    char Label[64]{};

    /**
     * \brief What the component is for.
     */
    ComponentCategory Category{ComponentCategory::General};

    /**
     * \brief What the component does, shown above its fields. Empty: nothing.
     */
    char Description[256]{};

    /**
     * \brief Whether the inspector neither shows the component nor offers to add it, because the editor shows it in a
     *  way of its own. It is saved with the scene all the same.
     */
    bool IsHiddenInInspector{};
};

}

#if defined(__cpp_impl_reflection)
/**
 * \brief Attaches a VE::Reflection::FieldInfo to a field, given by its designated initializers, before the type of the
 *  field: `VE_FIELD(.Min = 0.01f, .Format = "%.2f m") float Length{1.f};`
 */
#define VE_FIELD(...) [[=::VE::Reflection::FieldInfo{__VA_ARGS__}]]
/**
 * \brief Attaches a VE::Reflection::FieldInfo that is a constant, for a field that is like those of other components.
 */
#define VE_FIELD_AS(info) [[=info]]
/**
 * \brief Attaches a VE::Reflection::ComponentInfo to a component, given by its designated initializers, between struct
 *  and the name: `struct VE_COMPONENT(.Category = VE::Reflection::ComponentCategory::Physics) Rope {`
 */
#define VE_COMPONENT(...) [[=::VE::Reflection::ComponentInfo{__VA_ARGS__}]]
#else
/**
 * \brief Nothing, for the tools that cannot read an annotation yet, as clang-tidy with Clang 22. The macros go when
 *  they can.
 */
#define VE_FIELD(...)
#define VE_FIELD_AS(info)
#define VE_COMPONENT(...)
#endif
