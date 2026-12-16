#pragma once

#include "imgui.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <span>
#include <string>
#include <string_view>

// Reusable editor controls, so every panel looks and behaves the same way.
namespace EditorWidgets {

// Vector icons drawn with the ImGui draw list (no icon font required).
enum class Icon {
    Entity,
    Mesh,
    PointLight,
    DirectionalLight,
    Camera,
    Folder,
    File,
    Model,
    Image,
    Play,
    Pause,
    Step,
    Stop,
    Translate,
    Rotate,
    Scale,
    World,
    Local,
    Search,
    Info,
    Warning,
    Error,
    Plus,
    More,
    ChevronRight,
};

[[nodiscard]] ImU32 ToU32(ImVec4 color);

#pragma region Icons

// Draws icon centered at center, fitting a size x size square.
void DrawIcon(ImDrawList* drawList, Icon icon, ImVec2 center, float size, ImU32 color);

// An icon occupying a text-line-sized square at the cursor position (behaves like an item, e.g. for SameLine()).
void InlineIcon(Icon icon, ImVec4 color);

// A square, frame-height button showing an icon. Selected buttons are highlighted with the accent color.
bool IconButton(const char* id, Icon icon, const char* tooltip, bool selected = false);

#pragma endregion

#pragma region Properties

// Two-column "label | value" layout used by the inspector. Every *Property call adds a row.
bool BeginPropertyTable(const char* id);

void EndPropertyTable();

// min = max = 0 means no limits.
bool FloatProperty(const char* label, float& value, float speed = 0.05f, float min = 0.f, float max = 0.f,
                   const char* format = "%.3f");

bool UintProperty(const char* label, uint32_t& value, uint32_t min, uint32_t max);

bool BoolProperty(const char* label, bool& value);

// A choice among names: choice is the index of the chosen one.
bool ChoiceProperty(const char* label, int& choice, std::span<const char* const> names);

/**
 * @brief Adds a row with three drag fields, one for each coordinate, colored like the axes X, Y and Z.
 *
 * Clicking the letter of an axis resets that coordinate to resetValue, kept inside the limits.
 * @param label Label of the row.
 * @param value Vector edited by the user.
 * @param resetValue Value of a coordinate whose letter is clicked.
 * @param speed How much a coordinate changes for each pixel the mouse drags it.
 * @param min Smallest value of a coordinate. Min and max both 0: no limits.
 * @param max Largest value of a coordinate.
 * @param format printf format of a coordinate.
 * @return True if the user changed the vector.
 */
bool Vec3Property(const char* label, glm::vec3& value, float resetValue = 0.f, float speed = 0.05f, float min = 0.f,
                  float max = 0.f, const char* format = "%.3f");

/**
 * @brief Adds a row with two drag fields, one for each coordinate, colored like the axes they lie along.
 *
 * Clicking the letter of an axis resets that coordinate to resetValue, kept inside the limits.
 * @param label Label of the row.
 * @param value Vector edited by the user.
 * @param axes Letters of the two axes, as "XZ". X, Y and Z have the colors of the gizmo.
 * @param resetValue Value of a coordinate whose letter is clicked.
 * @param speed How much a coordinate changes for each pixel the mouse drags it.
 * @param min Smallest value of a coordinate. Min and max both 0: no limits.
 * @param max Largest value of a coordinate.
 * @param format printf format of a coordinate.
 * @return True if the user changed the vector.
 */
bool Vec2Property(const char* label, glm::vec2& value, const char* axes = "XY", float resetValue = 0.f, float speed = 0.05f,
                  float min = 0.f, float max = 0.f, const char* format = "%.3f");

/**
 * @brief Adds a row with two drag fields of whole numbers, one for each coordinate, colored like the axes they lie along.
 *
 * Clicking the letter of an axis resets that coordinate to min.
 * @param label Label of the row.
 * @param value Vector edited by the user.
 * @param min Smallest value of a coordinate.
 * @param max Largest value of a coordinate.
 * @param axes Letters of the two axes, as "XZ". X, Y and Z have the colors of the gizmo.
 * @return True if the user changed the vector.
 */
bool Uvec2Property(const char* label, glm::uvec2& value, uint32_t min, uint32_t max, const char* axes = "XY");

/**
 * @brief Adds a row with three drag fields of whole numbers, one for each coordinate, colored like the axes X, Y and Z.
 *
 * Clicking the letter of an axis resets that coordinate to min.
 * @param label Label of the row.
 * @param value Vector edited by the user.
 * @param min Smallest value of a coordinate.
 * @param max Largest value of a coordinate.
 * @return True if the user changed the vector.
 */
bool Uvec3Property(const char* label, glm::uvec3& value, uint32_t min, uint32_t max);

bool ColorProperty(const char* label, glm::vec3& color);

bool TextProperty(const char* label, std::string& text);

void ReadOnlyProperty(const char* label, const char* value);

#pragma endregion

// A framed, collapsible component section with an icon. When removeRequested is not null, a "..." menu offers to
// remove the component. Call EndComponent() only when it returned true.
bool BeginComponent(const char* label, Icon icon, ImVec4 iconColor, bool* removeRequested = nullptr);

void EndComponent();

#pragma region Other widgets

// A text field with a search icon and a clear button; returns true when the text changed.
// width is the total width (field + clear button); 0 fills the available width.
bool SearchField(const char* id, std::span<char> buffer, const char* hint = "Search...", float width = 0.f);

// Muted text centered in the remaining content region, for empty panels.
void EmptyState(const char* text);

#pragma endregion

// Case-insensitive substring match; an empty needle matches everything.
[[nodiscard]] bool ContainsIgnoreCase(std::string_view haystack, std::string_view needle);

}
