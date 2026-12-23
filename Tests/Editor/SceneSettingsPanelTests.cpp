#include "Core/Reflection/Annotations.h"
#include "Core/Reflection/EngineReflection.h"
#include "Core/Reflection/Registration.h"
#include "Editor/Panels/InspectorPanel.h"
#include "Editor/Panels/SceneSettingsPanel.h"
#include "Resources/PhysicsSettings.h"
#include "Support/ImGuiHarness.h"
#include "Support/PanelTest.h"

#include <entt/entt.hpp>
#include <glm/glm.hpp>
#include <gtest/gtest.h>

#include "imgui.h"
#include "imgui_internal.h"

namespace {

// Stands in for what a game decides for each of its scenes: the editor is built without it.
struct Weather {
    VE_FIELD(.Min = 0.f, .Max = 40.f)
    float WindSpeed{3.f};
};

class SceneSettingsPanelTest : public PanelTest {
protected:
    SceneSettingsPanelTest() { VE::Reflection::RegisterEngineComponents(); }

    // The descriptions are global: taken away so that they do not reach other tests.
    ~SceneSettingsPanelTest() override { entt::meta_reset(); }

    static ImGuiPath Property(const char* const settings, const char* const property) {
        return ImGuiPath{ImGuiHarness::FindWindow("Scene Settings")}.Str(settings).Str("Fields").Str(property);
    }

    SceneSettingsPanel Panel{};
};

}

TEST_F(SceneSettingsPanelTest, EditsTheSettingsWhereTheyAre) {
    const auto& settings{Registry.ctx().emplace<PhysicsSettings>()};
    Show(Panel);
    Gui.EnterText(Property("Physics Settings", "Gravity").Str("Y").Str("##value"), "-1.62");
    Gui.EnterText(Property("Physics Settings", "Friction").Str("##value"), "0.1");
    EXPECT_FLOAT_EQ(settings.Gravity.y, -1.62f) << "who has a reference to them sees the change";
    EXPECT_FLOAT_EQ(settings.Friction, 0.1f);
}

TEST_F(SceneSettingsPanelTest, EveryFieldThatIsSavedCanBeEdited) {
    const auto& settings{Registry.ctx().emplace<PhysicsSettings>()};
    Show(Panel);
    Gui.EnterText(Property("Physics Settings", "Origin").Str("X").Str("##value"), "500");
    EXPECT_FLOAT_EQ(settings.Origin.x, 500.f) << "the menu that was here before did not show it";
}

TEST_F(SceneSettingsPanelTest, KeepsTheLimitsOfTheFields) {
    const auto& settings{Registry.ctx().emplace<PhysicsSettings>()};
    Show(Panel);
    Gui.EnterText(Property("Physics Settings", "Substeps").Str("##value"), "0");
    EXPECT_EQ(settings.Substeps, 1u);
}

TEST_F(SceneSettingsPanelTest, DrawingAloneChangesNothing) {
    Registry.ctx().emplace<PhysicsSettings>().Substeps = 7;
    VE::Reflection::RegisterSettings<Weather>();
    Show(Panel);
    Gui.Frame(3);
    EXPECT_EQ(Registry.ctx().get<PhysicsSettings>().Substeps, 7u);
    EXPECT_EQ(Registry.ctx().find<Weather>(), nullptr);
}

TEST_F(SceneSettingsPanelTest, TheSettingsOfAGameAreAddedWhenTheUserChangesThem) {
    VE::Reflection::RegisterSettings<Weather>();
    Show(Panel);
    Gui.EnterText(Property("Weather", "Wind speed").Str("##value"), "100");
    const auto* const weather{Registry.ctx().find<Weather>()};
    ASSERT_NE(weather, nullptr);
    EXPECT_FLOAT_EQ(weather->WindSpeed, 40.f) << "inside their limits";
}

// As the layout of who used the editor before there was this panel.
TEST_F(SceneSettingsPanelTest, GoesBehindTheInspectorInALayoutThatDoesNotKnowIt) {
    InspectorPanel inspector{};
    bool isLaidOut{false};
    Gui.SetUI([&] {
        const auto dockSpace{ImGui::DockSpaceOverViewport()};
        if (!isLaidOut) {
            ImGui::DockBuilderDockWindow("Inspector", dockSpace);
            isLaidOut = true;
        }
        inspector.OnRender(Dispatcher, Registry);
        Panel.OnRender(Dispatcher, Registry);
    });
    Gui.Frame(5);
    const auto* const inspectorWindow{ImGuiHarness::FindWindow("Inspector")};
    const auto* const settingsWindow{ImGuiHarness::FindWindow("Scene Settings")};
    ASSERT_NE(settingsWindow, nullptr);
    ASSERT_NE(settingsWindow->DockNode, nullptr);
    EXPECT_EQ(settingsWindow->DockNode, inspectorWindow->DockNode);
    EXPECT_TRUE(inspectorWindow->DockTabIsVisible);
}

TEST_F(SceneSettingsPanelTest, CanBeDrawnWithoutAnySettings) {
    entt::meta_reset();
    EXPECT_NO_FATAL_FAILURE(Show(Panel));
}
