#pragma once

#include "imgui.h"
#include "imgui_internal.h"

#include <functional>
#include <initializer_list>
#include <string>
#include <string_view>

/**
 * \brief Finds the identifier that ImGui gives to an item, one step at a time: the window, then each identifier
 *  pushed, then the label.
 */
class ImGuiPath {
public:
    /**
     * \brief Starts from a window.
     * \param window The window that the item is in. The path of a null window finds nothing.
     */
    explicit ImGuiPath(const ImGuiWindow* window);

    /**
     * \brief Goes on with a label, or with a text that was pushed as an identifier.
     * \param label The label or the text.
     * \return The longer path.
     */
    [[nodiscard]] ImGuiPath Str(const char* label) const;

    /**
     * \brief Goes on with a number that was pushed as an identifier.
     * \param value The number.
     * \return The longer path.
     */
    [[nodiscard]] ImGuiPath Int(int value) const;

    /**
     * \brief Goes on with an address that was pushed as an identifier.
     * \param value The address.
     * \return The longer path.
     */
    [[nodiscard]] ImGuiPath Ptr(const void* value) const;

    /**
     * \brief Gives the identifier of the item at the end of the path.
     * \return The identifier.
     */
    [[nodiscard]] ImGuiID Id() const;

private:
    explicit ImGuiPath(ImGuiID id);

    ImGuiID _id{};
};

/**
 * \brief Runs an interface of ImGui with neither a renderer nor a window, and plays the part of the user. An action
 *  draws as many frames as it needs.
 */
class ImGuiHarness {
public:
    ImGuiHarness();

    ~ImGuiHarness();

    ImGuiHarness(const ImGuiHarness&) = delete;

    ImGuiHarness& operator=(const ImGuiHarness&) = delete;

    /**
     * \brief Chooses the interface that every frame draws.
     * \param drawUI Draws the interface.
     */
    void SetUI(std::function<void()> drawUI);

    /**
     * \brief Draws the interface.
     * \param count How many frames to draw.
     */
    void Frame(int count = 1);

#pragma region Queries

    /**
     * \brief Finds a window that is shown.
     * \param name The whole name of the window.
     * \return The window, null when it is not shown.
     */
    [[nodiscard]] static ImGuiWindow* FindWindow(const char* name);

    /**
     * \brief Finds a window that is shown by a part of its name, as for a child window.
     * \param text A part of the name of the window.
     * \return The first window found, null when there is none.
     */
    [[nodiscard]] static ImGuiWindow* FindWindowContaining(std::string_view text);

    /**
     * \brief Gives the popup that was opened last.
     * \return The popup, null when none is open.
     */
    [[nodiscard]] static ImGuiWindow* TopPopup();

#pragma endregion

#pragma region Items

    /**
     * \brief Chooses an item, such as a button, a menu item or a checkbox, as with the keyboard.
     * \param id The identifier of the item.
     */
    void Activate(ImGuiID id);

    /**
     * \brief Chooses an item, such as a button, a menu item or a checkbox, as with the keyboard.
     * \param path The path of the item.
     */
    void Activate(const ImGuiPath& path);

    /**
     * \brief Chooses an item of the popup that was opened last. The test fails when none is open.
     * \param label The label of the item.
     */
    void ChooseMenuItem(const char* label);

    /**
     * \brief Opens a menu of the main menu bar and chooses one of its items.
     * \param menu The label of the menu.
     * \param item The label of the item.
     */
    void ChooseMainMenuItem(const char* menu, const char* item);

    /**
     * \brief Replaces what a text field or a number field holds, and confirms it. The test fails when it cannot be
     *  edited.
     * \param id The identifier of the field.
     * \param text The new contents.
     */
    void EnterText(ImGuiID id, const char* text);

    /**
     * \brief Replaces what a text field or a number field holds, and confirms it. The test fails when it cannot be
     *  edited.
     * \param path The path of the field.
     * \param text The new contents.
     */
    void EnterText(const ImGuiPath& path, const char* text);

#pragma endregion

    /**
     * \brief Presses a key and releases it.
     * \param key The key.
     */
    void PressKey(ImGuiKey key);

#pragma region Mouse

    /**
     * \brief Moves the mouse.
     * \param position Where the mouse goes, in pixels from the top left corner of the screen.
     */
    void MoveMouse(ImVec2 position);

    /**
     * \brief Clicks where the mouse is.
     * \param button The mouse button.
     */
    void Click(ImGuiMouseButton button = ImGuiMouseButton_Left);

    /**
     * \brief Clicks twice with the left button where the mouse is.
     */
    void DoubleClick();

    /**
     * \brief Moves the mouse over an item.
     * \param id The identifier of the item.
     * \param window The window that the item is in.
     * \return Whether the item could be reached.
     */
    bool Hover(ImGuiID id, const ImGuiWindow* window);

    /**
     * \brief Moves the mouse over an item.
     * \param path The path of the item.
     * \param window The window that the item is in.
     * \return Whether the item could be reached.
     */
    bool Hover(const ImGuiPath& path, const ImGuiWindow* window);

#pragma endregion

    /**
     * \brief Gives what the interface copied. The clipboard of who runs the tests is never touched.
     * \return The text.
     */
    [[nodiscard]] const std::string& Clipboard() const;

private:
    std::function<void()> _drawUI{};

    std::string _clipboard{};
};
