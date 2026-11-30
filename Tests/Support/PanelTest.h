#pragma once

#include "ImGuiHarness.h"

#include "Editor/EditorTheme.h"
#include "Editor/IPanel.h"

#include <entt/entt.hpp>
#include <gtest/gtest.h>

// Draws one editor panel in a window covering most of the (virtual) screen.
class PanelTest : public testing::Test {
protected:
    PanelTest() {
        EditorTheme::LoadFonts();
        EditorTheme::Apply(1.f);
    }

    void Show(IPanel& panel) {
        Gui.SetUI([this, &panel] {
            if (panel.IsVisible) {
                ImGui::SetNextWindowPos(ImVec2{0.f, 0.f});
                ImGui::SetNextWindowSize(ImVec2{900.f, 400.f});
                panel.OnRender(Dispatcher, Registry);
            }
        });
        Gui.Frame(3);
    }

    // Declared first: they outlive the panels of the derived fixtures.
    ImGuiHarness Gui{};
    entt::registry Registry{};
    entt::dispatcher Dispatcher{};
};
