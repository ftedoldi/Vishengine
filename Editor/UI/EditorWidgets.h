#pragma once

#include "imgui.h"

#include <entt/entt.hpp>
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include <cstdint>
#include <span>
#include <string>
#include <string_view>

/**
 * \brief The controls of the editor, so that every panel looks and behaves the same way.
 */
namespace EditorWidgets {

/**
 * \brief The icons of the editor. They can be drawn at any size.
 */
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

/**
 * \brief Writes a color the way ImGui draws with it.
 * \param color The color, from 0 to 1.
 * \return The same color.
 */
[[nodiscard]] ImU32 ToU32(ImVec4 color);

#pragma region Icons

/**
 * \brief Draws an icon anywhere. It is not an item of ImGui: the icon takes no space.
 * \param drawList What the icon is drawn with.
 * \param icon The icon.
 * \param center The center of the icon, in screen coordinates.
 * \param size The side of the square that the icon is in, in pixels.
 * \param color The color of the icon.
 */
void DrawIcon(ImDrawList* drawList, Icon icon, ImVec2 center, float size, ImU32 color);

/**
 * \brief Draws an icon as large as a line of text, as an item of ImGui.
 * \param icon The icon.
 * \param color The color of the icon.
 */
void InlineIcon(Icon icon, ImVec4 color);

/**
 * \brief Draws a square button with an icon.
 * \param id The name of the button for ImGui, not shown.
 * \param icon The icon.
 * \param tooltip The text shown when the mouse is over the button, null for none.
 * \param selected Whether the button is highlighted, e.g. for the tool in use.
 * \return Whether the user pressed it.
 */
bool IconButton(const char* id, Icon icon, const char* tooltip, bool selected = false);

#pragma endregion

#pragma region Properties

/**
 * \brief Begins a table of properties, a row for each: its name and its value. The functions below add the rows.
 * \param id The name of the table for ImGui, not shown.
 * \return Whether the table is visible. Add the rows and call EndPropertyTable() only if it is.
 */
bool BeginPropertyTable(const char* id);

/**
 * \brief Ends a table of properties.
 */
void EndPropertyTable();

/**
 * \brief Adds a number that the user can change.
 * \param label The name of the property.
 * \param value The number.
 * \param speed How much the number changes for each pixel that the mouse is dragged.
 * \param min The smallest number that can be chosen. There are no limits when this and max are 0.
 * \param max The largest number that can be chosen.
 * \param format How the number is written, as for printf.
 * \return Whether the user changed it.
 */
bool FloatProperty(const char* label, float& value, float speed = 0.05f, float min = 0.f, float max = 0.f,
                   const char* format = "%.3f");

/**
 * \brief Adds a whole number that the user can change.
 * \param label The name of the property.
 * \param value The number.
 * \param min The smallest number that can be chosen.
 * \param max The largest number that can be chosen.
 * \return Whether the user changed it.
 */
bool UintProperty(const char* label, uint32_t& value, uint32_t min, uint32_t max);

/**
 * \brief Adds a whole number, negative too, that the user can change.
 * \param label The name of the property.
 * \param value The number.
 * \param min The smallest number that can be chosen.
 * \param max The largest number that can be chosen.
 * \return Whether the user changed it.
 */
bool IntProperty(const char* label, int32_t& value, int32_t min, int32_t max);

/**
 * \brief Adds a check box.
 * \param label The name of the property.
 * \param value Whether the box is checked.
 * \return Whether the user changed it.
 */
bool BoolProperty(const char* label, bool& value);

/**
 * \brief Adds a choice among names.
 * \param label The name of the property.
 * \param choice The index of the chosen name.
 * \param names The names to choose from.
 * \return Whether the user changed it.
 */
bool ChoiceProperty(const char* label, int& choice, std::span<const char* const> names);

/**
 * \brief Adds three numbers, one for each axis. A click on the letter of an axis resets its number.
 * \param label The name of the property.
 * \param value The three numbers.
 * \param resetValue What a number becomes when it is reset, kept inside the limits.
 * \param speed How much a number changes for each pixel that the mouse is dragged.
 * \param min The smallest number that can be chosen. There are no limits when this and max are 0.
 * \param max The largest number that can be chosen.
 * \param format How the numbers are written, as for printf.
 * \return Whether the user changed one of them.
 */
bool Vec3Property(const char* label, glm::vec3& value, float resetValue = 0.f, float speed = 0.05f, float min = 0.f,
                  float max = 0.f, const char* format = "%.3f");

/**
 * \brief Adds two numbers, one for each axis they lie along. A click on the letter of an axis resets its number.
 * \param label The name of the property.
 * \param value The two numbers.
 * \param axes The letters of the two axes, as "XZ". X, Y and Z have the colors of the gizmo.
 * \param resetValue What a number becomes when it is reset, kept inside the limits.
 * \param speed How much a number changes for each pixel that the mouse is dragged.
 * \param min The smallest number that can be chosen. There are no limits when this and max are 0.
 * \param max The largest number that can be chosen.
 * \param format How the numbers are written, as for printf.
 * \return Whether the user changed one of them.
 */
bool Vec2Property(const char* label, glm::vec2& value, const char* axes = "XY", float resetValue = 0.f, float speed = 0.05f,
                  float min = 0.f, float max = 0.f, const char* format = "%.3f");

/**
 * \brief Adds four numbers. Without letters, which would leave no room for them.
 * \param label The name of the property.
 * \param value The four numbers.
 * \param speed How much a number changes for each pixel that the mouse is dragged.
 * \param min The smallest number that can be chosen. There are no limits when this and max are 0.
 * \param max The largest number that can be chosen.
 * \param format How the numbers are written, as for printf.
 * \return Whether the user changed one of them.
 */
bool Vec4Property(const char* label, glm::vec4& value, float speed = 0.05f, float min = 0.f, float max = 0.f, const char* format = "%.3f");

/**
 * \brief Adds a rotation, as the degrees around the three axes. The degrees that the user writes stay as they are as
 *  long as nobody else changes the rotation, which many other degrees describe too.
 * \param label The name of the property.
 * \param rotation The rotation, of length 1.
 * \return Whether the user changed it.
 */
bool RotationProperty(const char* label, glm::quat& rotation);

/**
 * \brief Adds two whole numbers, one for each axis they lie along. A click on the letter of an axis resets its number
 *  to the smallest.
 * \param label The name of the property.
 * \param value The two numbers.
 * \param min The smallest number that can be chosen.
 * \param max The largest number that can be chosen.
 * \param axes The letters of the two axes, as "XZ". X, Y and Z have the colors of the gizmo.
 * \return Whether the user changed one of them.
 */
bool Uvec2Property(const char* label, glm::uvec2& value, uint32_t min, uint32_t max, const char* axes = "XY");

/**
 * \brief Adds three whole numbers, one for each axis. A click on the letter of an axis resets its number to the
 *  smallest.
 * \param label The name of the property.
 * \param value The three numbers.
 * \param min The smallest number that can be chosen.
 * \param max The largest number that can be chosen.
 * \return Whether the user changed one of them.
 */
bool Uvec3Property(const char* label, glm::uvec3& value, uint32_t min, uint32_t max);

/**
 * \brief Adds a color that the user can change.
 * \param label The name of the property.
 * \param color The color, from 0 to 1.
 * \return Whether the user changed it.
 */
bool ColorProperty(const char* label, glm::vec3& color);

/**
 * \brief Adds a color that the user can change, with how much it covers what is behind.
 * \param label The name of the property.
 * \param color The color, from 0 to 1. In w, 0 is transparent.
 * \return Whether the user changed it.
 */
bool ColorProperty(const char* label, glm::vec4& color);

/**
 * \brief Adds a text that the user can change. It changes when the user presses Enter or leaves the field, not at
 *  every key.
 * \param label The name of the property.
 * \param text The text. Only its first 255 bytes are left when the user changes it.
 * \return Whether the user changed it.
 */
bool TextProperty(const char* label, std::string& text);

/**
 * \brief Adds a reference to an entity. The user drops another one on it, from the hierarchy, or takes it away.
 * \param label The name of the property.
 * \param entity The entity, null for none.
 * \param name What is shown for the entity.
 * \return Whether the user changed it.
 */
bool EntityProperty(const char* label, entt::entity& entity, const char* name);

/**
 * \brief Adds a text that the user cannot change.
 * \param label The name of the property.
 * \param value The text.
 */
void ReadOnlyProperty(const char* label, const char* value);

/**
 * \brief Begins the properties of a value that is made of others. They are the ones that are added until
 *  EndPropertyGroup(), under its name.
 * \param label The name of the value.
 */
void BeginPropertyGroup(const char* label);

/**
 * \brief Ends the properties of a value that is made of others.
 */
void EndPropertyGroup();

#pragma endregion

/**
 * \brief Begins the section of a component, with an icon, that the user can open and close.
 * \param label The name of the component, which only one section of a panel can have.
 * \param icon The icon of the component.
 * \param iconColor The color of the icon.
 * \param removeRequested Gets whether the user asked to remove the component. When null the user cannot ask it.
 * \return Whether the section is open. Draw what is in it and call EndComponent() only if it is.
 */
bool BeginComponent(const char* label, Icon icon, ImVec4 iconColor, bool* removeRequested = nullptr);

/**
 * \brief Ends the section of a component.
 */
void EndComponent();

#pragma region Other widgets

/**
 * \brief Draws a field for the text to look for, with a button to clear it.
 * \param id The name of the field for ImGui, not shown.
 * \param buffer The text, which ends with a 0 and can be as long as there is room.
 * \param hint What is shown while there is no text.
 * \param width The width of the field with its button, in pixels. With 0 it takes all the room there is.
 * \return Whether the text changed.
 */
bool SearchField(const char* id, std::span<char> buffer, const char* hint = "Search...", float width = 0.f);

/**
 * \brief Writes a text in the middle of a panel that has nothing to show.
 * \param text The text.
 */
void EmptyState(const char* text);

#pragma endregion

/**
 * \brief Tells whether a text contains another one, with small and capital letters being the same.
 * \param haystack The text to look in.
 * \param needle The text to look for. An empty one is in every text.
 * \return Whether the text is there.
 */
[[nodiscard]] bool ContainsIgnoreCase(std::string_view haystack, std::string_view needle);

}
