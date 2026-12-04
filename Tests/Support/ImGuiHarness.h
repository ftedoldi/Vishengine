#pragma once

#include "imgui.h"
#include "imgui_internal.h"

#include <functional>
#include <initializer_list>
#include <string>
#include <string_view>

// Computes the ID ImGui gives to an item, following the ID stack from its window:
//   ImGuiPath{window}.Int(3).Str("Transform").Str("##value").Id()
class ImGuiPath {
public:
    explicit ImGuiPath(const ImGuiWindow* window);

    [[nodiscard]] ImGuiPath Str(const char* label) const;

    [[nodiscard]] ImGuiPath Int(int value) const;

    [[nodiscard]] ImGuiPath Ptr(const void* value) const;

    [[nodiscard]] ImGuiID Id() const;

private:
    explicit ImGuiPath(ImGuiID id);

    ImGuiID _id{};
};

// Runs ImGui without a renderer nor a platform window, and plays the part of the user.
// Every action runs as many frames as it needs, drawing the UI passed to SetUI().
class ImGuiHarness {
public:
    ImGuiHarness();

    ~ImGuiHarness();

    ImGuiHarness(const ImGuiHarness&) = delete;

    ImGuiHarness& operator=(const ImGuiHarness&) = delete;

    // The UI drawn every frame.
    void SetUI(std::function<void()> drawUI);

    void Frame(int count = 1);

#pragma region Queries

    // The (visible) window with exactly this name, or null.
    [[nodiscard]] static ImGuiWindow* FindWindow(const char* name);

    // The (visible) window whose name contains text, e.g. a child window.
    [[nodiscard]] static ImGuiWindow* FindWindowContaining(std::string_view text);

    // The popup opened last, or null.
    [[nodiscard]] static ImGuiWindow* TopPopup();

#pragma endregion

#pragma region Items

    // Activates an item (button, menu item, checkbox...) as if it was chosen with the keyboard.
    void Activate(ImGuiID id);

    void Activate(const ImGuiPath& path);

    // Activates "label" in the popup opened last.
    void ChooseMenuItem(const char* label);

    // Opens a menu of the main menu bar and chooses one of its items.
    void ChooseMainMenuItem(const char* menu, const char* item);

    // Starts editing a text or drag field, replaces its content and presses Enter.
    void EnterText(ImGuiID id, const char* text);

    void EnterText(const ImGuiPath& path, const char* text);

#pragma endregion

    void PressKey(ImGuiKey key);

#pragma region Mouse

    void MoveMouse(ImVec2 position);

    void Click(ImGuiMouseButton button = ImGuiMouseButton_Left);

    void DoubleClick();

    // Moves the mouse around window until the item is hovered. Returns false when it cannot be reached.
    bool Hover(ImGuiID id, const ImGuiWindow* window);

    bool Hover(const ImGuiPath& path, const ImGuiWindow* window);

#pragma endregion

    [[nodiscard]] const std::string& Clipboard() const;

private:
    std::function<void()> _drawUI{};

    std::string _clipboard{};
};
