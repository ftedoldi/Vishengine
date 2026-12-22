#pragma once

#include "ImGuiHarness.h"

#include "Editor/UI/EditorTheme.h"
#include "Editor/Panels/IPanel.h"

#include <entt/entt.hpp>
#include <gtest/gtest.h>

/**
 * \brief Gives a test an empty scene and an interface to draw a panel of the editor in.
 */
class PanelTest : public testing::Test {
protected:
    PanelTest();

    /**
     * \brief Draws a panel from now on, as large as most of the screen.
     * \param panel The panel to draw. It must live until the last frame.
     */
    void Show(IPanel& panel);

    /**
     * \brief The interface, and who uses it.
     */
    ImGuiHarness Gui{};
    entt::registry Registry{};
    entt::dispatcher Dispatcher{};
};
