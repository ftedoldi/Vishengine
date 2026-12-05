#include "ImGuiHarness.h"

#include "ImGuizmo.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <utility>
#include <vector>

namespace {

// From first, a step at a time, while before end: counted, so that the rounding of a float that grows cannot add or lose one.
std::vector<float> Steps(const float first, const float end, const float step) {
    std::vector<float> steps{};
    for (int i{0}; first + static_cast<float>(i) * step < end; ++i) {
        steps.push_back(first + static_cast<float>(i) * step);
    }
    return steps;
}

// There is no renderer: acknowledge the texture requests as a backend would.
void AcknowledgeTextures() {
    for (ImTextureData* const texture : ImGui::GetPlatformIO().Textures) {
        if (texture->Status == ImTextureStatus_WantDestroy) {
            texture->SetTexID(ImTextureID_Invalid);
            texture->SetStatus(ImTextureStatus_Destroyed);
        } else if (texture->Status != ImTextureStatus_Destroyed) {
            texture->SetTexID(static_cast<ImTextureID>(1));
            texture->SetStatus(ImTextureStatus_OK);
        }
    }
}

}

ImGuiPath::ImGuiPath(const ImGuiWindow* const window) : _id{window ? window->ID : 0} {}

ImGuiPath ImGuiPath::Str(const char* const label) const {
    return ImGuiPath{ImHashStr(label, 0, _id)};
}

ImGuiPath ImGuiPath::Int(const int value) const {
    return ImGuiPath{ImHashData(&value, sizeof(value), _id)};
}

ImGuiPath ImGuiPath::Ptr(const void* const value) const {
    return ImGuiPath{ImHashData(&value, sizeof(value), _id)};
}

ImGuiID ImGuiPath::Id() const {
    return _id;
}

ImGuiPath::ImGuiPath(const ImGuiID id) : _id{id} {}

ImGuiHarness::ImGuiHarness() {
    ImGui::CreateContext();

    auto& io{ImGui::GetIO()};
    io.IniFilename = nullptr;
    io.LogFilename = nullptr;
    // As in GUIDrawer.
    io.ConfigWindowsMoveFromTitleBarOnly = true;
    io.DisplaySize = ImVec2{1280.f, 720.f};
    io.DeltaTime = 1.f / 60.f;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_DockingEnable;
    io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures | ImGuiBackendFlags_RendererHasVtxOffset;

    // Never touch the clipboard of whoever runs the tests.
    auto& platform{ImGui::GetPlatformIO()};
    platform.Platform_ClipboardUserData = this;
    platform.Platform_SetClipboardTextFn = [](ImGuiContext*, const char* const text) {
        static_cast<ImGuiHarness*>(ImGui::GetPlatformIO().Platform_ClipboardUserData)->_clipboard = text;
    };
    platform.Platform_GetClipboardTextFn = [](ImGuiContext*) {
        return static_cast<ImGuiHarness*>(ImGui::GetPlatformIO().Platform_ClipboardUserData)->_clipboard.c_str();
    };
}

ImGuiHarness::~ImGuiHarness() {
    for (ImTextureData* const texture : ImGui::GetPlatformIO().Textures) {
        texture->SetTexID(ImTextureID_Invalid);
        texture->SetStatus(ImTextureStatus_Destroyed);
    }
    ImGui::DestroyContext();
}

void ImGuiHarness::SetUI(std::function<void()> drawUI) {
    _drawUI = std::move(drawUI);
}

void ImGuiHarness::Frame(const int count) {
    for (int i{0}; i < count; ++i) {
        ImGui::NewFrame();
        ImGuizmo::BeginFrame();
        if (_drawUI) {
            _drawUI();
        }
        ImGui::Render();
        AcknowledgeTextures();
    }
}

#pragma region Queries

ImGuiWindow* ImGuiHarness::FindWindow(const char* const name) {
    auto* const window{ImGui::FindWindowByName(name)};
    return window && window->WasActive ? window : nullptr;
}

ImGuiWindow* ImGuiHarness::FindWindowContaining(const std::string_view text) {
    for (ImGuiWindow* const window : ImGui::GetCurrentContext()->Windows) {
        if (window->WasActive && std::string_view{window->Name}.find(text) != std::string_view::npos) {
            return window;
        }
    }
    return nullptr;
}

ImGuiWindow* ImGuiHarness::TopPopup() {
    auto& stack{ImGui::GetCurrentContext()->OpenPopupStack};
    return stack.empty() ? nullptr : stack.back().Window;
}

#pragma endregion

#pragma region Items

void ImGuiHarness::Activate(const ImGuiID id) {
    ImGui::ActivateItemByID(id);
    // Activated in the first frame; popups opened by the item appear in the following ones.
    Frame(3);
}

void ImGuiHarness::Activate(const ImGuiPath& path) {
    Activate(path.Id());
}

void ImGuiHarness::ChooseMenuItem(const char* const label) {
    const auto* const popup{TopPopup()};
    ASSERT_NE(popup, nullptr) << "no popup is open, cannot choose '" << label << "'";
    // A menu item is a nameless selectable inside an ID scope named after the label.
    Activate(ImGuiPath{popup}.Str(label).Str(""));
}

void ImGuiHarness::ChooseMainMenuItem(const char* const menu, const char* const item) {
    const auto* const menuBar{FindWindow("##MainMenuBar")};
    ASSERT_NE(menuBar, nullptr);
    Activate(ImGuiPath{menuBar}.Str("##MenuBar").Str(menu).Str(""));
    ChooseMenuItem(item);
}

void ImGuiHarness::EnterText(const ImGuiID id, const char* const text) {
    ImGui::ActivateItemByID(id);
    ImGui::GetCurrentContext()->NavNextActivateFlags = ImGuiActivateFlags_PreferInput;
    Frame(2);
    ASSERT_EQ(ImGui::GetCurrentContext()->ActiveId, id) << "the field could not be edited";
    ImGui::GetIO().AddKeyEvent(ImGuiMod_Ctrl, true);
    PressKey(ImGuiKey_A);
    ImGui::GetIO().AddKeyEvent(ImGuiMod_Ctrl, false);
    Frame();
    ImGui::GetIO().AddInputCharactersUTF8(text);
    // Characters typed together may be spread over several frames.
    Frame(3);
    PressKey(ImGuiKey_Enter);
    Frame();
}

void ImGuiHarness::EnterText(const ImGuiPath& path, const char* const text) {
    EnterText(path.Id(), text);
}

#pragma endregion

void ImGuiHarness::PressKey(const ImGuiKey key) {
    ImGui::GetIO().AddKeyEvent(key, true);
    Frame();
    ImGui::GetIO().AddKeyEvent(key, false);
    Frame();
}

#pragma region Mouse

void ImGuiHarness::MoveMouse(const ImVec2 position) {
    ImGui::GetIO().AddMousePosEvent(position.x, position.y);
    // The hovered window is computed at the beginning of a frame, the hovered item while it is drawn.
    Frame(2);
}

void ImGuiHarness::Click(const ImGuiMouseButton button) {
    ImGui::GetIO().AddMouseButtonEvent(button, true);
    Frame();
    ImGui::GetIO().AddMouseButtonEvent(button, false);
    Frame(2);
}

void ImGuiHarness::DoubleClick() {
    auto& io{ImGui::GetIO()};
    for (int i{0}; i < 2; ++i) {
        io.AddMouseButtonEvent(ImGuiMouseButton_Left, true);
        Frame();
        io.AddMouseButtonEvent(ImGuiMouseButton_Left, false);
        Frame();
    }
    Frame();
}

bool ImGuiHarness::Hover(const ImGuiID id, const ImGuiWindow* const window) {
    if (!window) {
        return false;
    }
    // Smaller than any item of the editor.
    constexpr float xStep{14.f};
    constexpr float yStep{8.f};
    const ImRect area{window->InnerRect};

    // The left border is tried last: there, a click on a tree row would fall on its expansion arrow.
    constexpr float leftBorder{60.f};
    auto columns{Steps(area.Min.x + leftBorder, area.Max.x, xStep)};
    columns.append_range(Steps(area.Min.x + 3.f, std::min(area.Min.x + leftBorder, area.Max.x), xStep));

    for (const float y : Steps(area.Min.y + 2.f, area.Max.y, yStep)) {
        for (const float x : columns) {
            ImGui::GetIO().AddMousePosEvent(x, y);
            Frame();
            if (ImGui::GetCurrentContext()->HoveredId == id) {
                Frame();
                return true;
            }
        }
    }
    return false;
}

bool ImGuiHarness::Hover(const ImGuiPath& path, const ImGuiWindow* const window) {
    return Hover(path.Id(), window);
}

#pragma endregion

const std::string& ImGuiHarness::Clipboard() const {
    return _clipboard;
}
