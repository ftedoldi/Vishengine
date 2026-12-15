#pragma once

#include "ImGuiHarness.h"

#include "Editor/UI/EditorTheme.h"
#include "Editor/Panels/IPanel.h"

#include <entt/entt.hpp>
#include <gtest/gtest.h>

// Draws one editor panel in a window covering most of the (virtual) screen.
class PanelTest : public testing::Test {
protected:
    PanelTest();

    void Show(IPanel& panel);

    // Declared first: they outlive the panels of the derived fixtures.
    ImGuiHarness Gui{};
    entt::registry Registry{};
    entt::dispatcher Dispatcher{};
};
