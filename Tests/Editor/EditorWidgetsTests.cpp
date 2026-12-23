#include "Support/GlmTesting.h"
#include "Support/ImGuiHarness.h"

#include "Editor/UI/EditorTheme.h"
#include "Editor/UI/EditorWidgets.h"

#include <gtest/gtest.h>

#include <string>

// ---------------------------------------------------------------------------------------------------------------------
// ContainsIgnoreCase
// ---------------------------------------------------------------------------------------------------------------------

TEST(ContainsIgnoreCase, MatchesRegardlessOfCase) {
    EXPECT_TRUE(EditorWidgets::ContainsIgnoreCase("Directional Light", "light"));
    EXPECT_TRUE(EditorWidgets::ContainsIgnoreCase("directional light", "LIGHT"));
    EXPECT_TRUE(EditorWidgets::ContainsIgnoreCase("Cube", "Cube"));
}

TEST(ContainsIgnoreCase, MatchesAtTheBeginningMiddleAndEnd) {
    EXPECT_TRUE(EditorWidgets::ContainsIgnoreCase("abcdef", "abc"));
    EXPECT_TRUE(EditorWidgets::ContainsIgnoreCase("abcdef", "cd"));
    EXPECT_TRUE(EditorWidgets::ContainsIgnoreCase("abcdef", "def"));
}

TEST(ContainsIgnoreCase, RejectsWhatIsNotThere) {
    EXPECT_FALSE(EditorWidgets::ContainsIgnoreCase("Cube", "Sphere"));
    EXPECT_FALSE(EditorWidgets::ContainsIgnoreCase("Cube", "Cubes"));
    EXPECT_FALSE(EditorWidgets::ContainsIgnoreCase("", "a"));
}

TEST(ContainsIgnoreCase, AnEmptyNeedleMatchesEverything) {
    EXPECT_TRUE(EditorWidgets::ContainsIgnoreCase("Cube", ""));
    EXPECT_TRUE(EditorWidgets::ContainsIgnoreCase("", ""));
}

TEST(ContainsIgnoreCase, AcceptsNonAsciiText) {
    EXPECT_TRUE(EditorWidgets::ContainsIgnoreCase("Citt\xC3\xA0", "\xC3\xA0"));
    EXPECT_FALSE(EditorWidgets::ContainsIgnoreCase("Citta", "\xC3\xA0"));
}

TEST(EditorWidgets, ToU32ConvertsColors) {
    EXPECT_EQ(EditorWidgets::ToU32(ImVec4(1.f, 0.f, 0.f, 1.f)), IM_COL32(255, 0, 0, 255));
    EXPECT_EQ(EditorWidgets::ToU32(ImVec4(0.f, 0.f, 1.f, 0.f)), IM_COL32(0, 0, 255, 0));
}

// ---------------------------------------------------------------------------------------------------------------------
// Widgets
// ---------------------------------------------------------------------------------------------------------------------

namespace {

class EditorWidgetsTest : public testing::Test {
protected:
    // Draws the widget under test in a window.
    void Show(std::function<void()> draw) {
        Gui.SetUI([draw = std::move(draw)] {
            ImGui::SetNextWindowPos(ImVec2{0.f, 0.f});
            ImGui::SetNextWindowSize(ImVec2{500.f, 400.f});
            ImGui::Begin("Test");
            draw();
            ImGui::End();
        });
        Gui.Frame(2);
    }

    static ImGuiPath Path() { return ImGuiPath{ImGuiHarness::FindWindow("Test")}; }

    ImGuiHarness Gui{};
};

}

TEST_F(EditorWidgetsTest, EveryIconCanBeDrawn) {
    using EditorWidgets::Icon;
    Show([] {
        for (int icon{0}; icon <= static_cast<int>(Icon::ChevronRight); ++icon) {
            auto* const drawList{ImGui::GetWindowDrawList()};
            const int vertexCount{drawList->VtxBuffer.Size};
            EditorWidgets::DrawIcon(drawList, static_cast<Icon>(icon), ImVec2{100.f, 100.f}, 16.f, IM_COL32_WHITE);
            EXPECT_GT(drawList->VtxBuffer.Size, vertexCount) << "icon " << icon << " draws nothing";
        }
    });
}

TEST_F(EditorWidgetsTest, IconButtonReportsClicks) {
    int clicks{0};
    Show([&clicks] {
        if (EditorWidgets::IconButton("##Button", EditorWidgets::Icon::Plus, "Tooltip")) {
            ++clicks;
        }
    });
    EXPECT_EQ(clicks, 0);
    ASSERT_TRUE(Gui.Hover(Path().Str("##Button"), ImGuiHarness::FindWindow("Test")));
    Gui.Click();
    EXPECT_EQ(clicks, 1);
}

TEST_F(EditorWidgetsTest, DisabledIconButtonIgnoresClicks) {
    int clicks{0};
    Show([&clicks] {
        ImGui::BeginDisabled();
        if (EditorWidgets::IconButton("##Button", EditorWidgets::Icon::Plus, "Tooltip")) {
            ++clicks;
        }
        ImGui::EndDisabled();
    });
    const auto contentStart{ImGuiHarness::FindWindow("Test")->DC.CursorStartPos};
    Gui.MoveMouse(ImVec2{contentStart.x + 5.f, contentStart.y + 5.f});
    Gui.Click();
    EXPECT_EQ(clicks, 0);
}

TEST_F(EditorWidgetsTest, FloatPropertyEditsTheValue) {
    float value{1.f};
    int changes{0};
    Show([&] {
        if (EditorWidgets::BeginPropertyTable("Table")) {
            changes += EditorWidgets::FloatProperty("Value", value, 0.1f, 0.f, 10.f) ? 1 : 0;
            EditorWidgets::EndPropertyTable();
        }
    });
    EXPECT_EQ(changes, 0);
    Gui.EnterText(Path().Str("Table").Str("Value").Str("##value"), "2.5");
    EXPECT_FLOAT_EQ(value, 2.5f);
    EXPECT_GE(changes, 1);
}

TEST_F(EditorWidgetsTest, FloatPropertyClampsTypedValues) {
    float value{1.f};
    Show([&] {
        if (EditorWidgets::BeginPropertyTable("Table")) {
            EditorWidgets::FloatProperty("Value", value, 0.1f, 0.f, 10.f);
            EditorWidgets::EndPropertyTable();
        }
    });
    Gui.EnterText(Path().Str("Table").Str("Value").Str("##value"), "500");
    EXPECT_FLOAT_EQ(value, 10.f);
    Gui.EnterText(Path().Str("Table").Str("Value").Str("##value"), "-500");
    EXPECT_FLOAT_EQ(value, 0.f);
}

TEST_F(EditorWidgetsTest, FloatPropertyHasNoLimitsByDefault) {
    float value{1.f};
    Show([&] {
        if (EditorWidgets::BeginPropertyTable("Table")) {
            EditorWidgets::FloatProperty("Value", value);
            EditorWidgets::EndPropertyTable();
        }
    });
    Gui.EnterText(Path().Str("Table").Str("Value").Str("##value"), "2.5");
    EXPECT_FLOAT_EQ(value, 2.5f);
}

TEST_F(EditorWidgetsTest, Vec3PropertyEditsEveryAxis) {
    glm::vec3 value{1.f, 2.f, 3.f};
    Show([&] {
        if (EditorWidgets::BeginPropertyTable("Table")) {
            EditorWidgets::Vec3Property("Vector", value);
            EditorWidgets::EndPropertyTable();
        }
    });
    const auto property{Path().Str("Table").Str("Vector")};
    Gui.EnterText(property.Str("X").Str("##value"), "10");
    EXPECT_VEC3_NEAR(value, glm::vec3(10.f, 2.f, 3.f), 1e-5f);
    Gui.EnterText(property.Str("Y").Str("##value"), "20");
    EXPECT_VEC3_NEAR(value, glm::vec3(10.f, 20.f, 3.f), 1e-5f);
    Gui.EnterText(property.Str("Z").Str("##value"), "30");
    EXPECT_VEC3_NEAR(value, glm::vec3(10.f, 20.f, 30.f), 1e-5f);
}

TEST_F(EditorWidgetsTest, Vec3PropertyAxisButtonsResetOneComponent) {
    glm::vec3 value{1.f, 2.f, 3.f};
    int changes{0};
    Show([&] {
        if (EditorWidgets::BeginPropertyTable("Table")) {
            changes += EditorWidgets::Vec3Property("Vector", value, 7.f) ? 1 : 0;
            EditorWidgets::EndPropertyTable();
        }
    });
    Gui.Activate(Path().Str("Table").Str("Vector").Str("Y").Str("Y"));
    EXPECT_VEC3_NEAR(value, glm::vec3(1.f, 7.f, 3.f), 0.f);
    EXPECT_EQ(changes, 1);
}

TEST_F(EditorWidgetsTest, Vec3PropertyKeepsEachCoordinateInsideTheLimits) {
    glm::vec3 value{1.f, 2.f, 3.f};
    Show([&] {
        if (EditorWidgets::BeginPropertyTable("Table")) {
            EditorWidgets::Vec3Property("Vector", value, 0.f, 0.05f, 0.5f, 4.f);
            EditorWidgets::EndPropertyTable();
        }
    });
    const auto property{Path().Str("Table").Str("Vector")};
    Gui.EnterText(property.Str("X").Str("##value"), "0");
    Gui.EnterText(property.Str("Z").Str("##value"), "9");
    EXPECT_VEC3_NEAR(value, glm::vec3(0.5f, 2.f, 4.f), 0.f);
}

TEST_F(EditorWidgetsTest, AnAxisButtonResetsInsideTheLimits) {
    glm::vec3 value{1.f, 2.f, 3.f};
    Show([&] {
        if (EditorWidgets::BeginPropertyTable("Table")) {
            EditorWidgets::Vec3Property("Vector", value, 0.f, 0.05f, 0.5f, 4.f);
            EditorWidgets::EndPropertyTable();
        }
    });
    Gui.Activate(Path().Str("Table").Str("Vector").Str("Y").Str("Y"));
    EXPECT_VEC3_NEAR(value, glm::vec3(1.f, 0.5f, 3.f), 0.f);
}

TEST_F(EditorWidgetsTest, Vec2PropertyNamesItsFieldsAfterTheirAxes) {
    glm::vec2 value{1.f, 2.f};
    Show([&] {
        if (EditorWidgets::BeginPropertyTable("Table")) {
            EditorWidgets::Vec2Property("Size", value, "XZ");
            EditorWidgets::EndPropertyTable();
        }
    });
    const auto property{Path().Str("Table").Str("Size")};
    Gui.EnterText(property.Str("X").Str("##value"), "10");
    Gui.EnterText(property.Str("Z").Str("##value"), "20");
    EXPECT_EQ(value, glm::vec2(10.f, 20.f));
}

TEST_F(EditorWidgetsTest, Vec2PropertyKeepsEachCoordinateInsideTheLimits) {
    glm::vec2 value{1.f, 2.f};
    Show([&] {
        if (EditorWidgets::BeginPropertyTable("Table")) {
            EditorWidgets::Vec2Property("Size", value, "XY", 0.f, 0.05f, 0.5f, 5.f);
            EditorWidgets::EndPropertyTable();
        }
    });
    const auto property{Path().Str("Table").Str("Size")};
    Gui.EnterText(property.Str("X").Str("##value"), "0");
    Gui.EnterText(property.Str("Y").Str("##value"), "50");
    EXPECT_EQ(value, glm::vec2(0.5f, 5.f));
}

TEST_F(EditorWidgetsTest, Uvec2PropertyKeepsEachCoordinateInsideTheLimits) {
    glm::uvec2 value{3, 4};
    Show([&] {
        if (EditorWidgets::BeginPropertyTable("Table")) {
            EditorWidgets::Uvec2Property("Squares", value, 1, 10, "XZ");
            EditorWidgets::EndPropertyTable();
        }
    });
    const auto property{Path().Str("Table").Str("Squares")};
    Gui.EnterText(property.Str("X").Str("##value"), "0");
    Gui.EnterText(property.Str("Z").Str("##value"), "50");
    EXPECT_EQ(value, glm::uvec2(1, 10));
}

TEST_F(EditorWidgetsTest, Uvec2PropertyAxisButtonsResetOneCoordinateToTheSmallest) {
    glm::uvec2 value{3, 4};
    Show([&] {
        if (EditorWidgets::BeginPropertyTable("Table")) {
            EditorWidgets::Uvec2Property("Squares", value, 2, 10);
            EditorWidgets::EndPropertyTable();
        }
    });
    Gui.Activate(Path().Str("Table").Str("Squares").Str("Y").Str("Y"));
    EXPECT_EQ(value, glm::uvec2(3, 2));
}

TEST_F(EditorWidgetsTest, Uvec3PropertyKeepsEachCoordinateInsideTheLimits) {
    glm::uvec3 value{3, 4, 5};
    Show([&] {
        if (EditorWidgets::BeginPropertyTable("Table")) {
            EditorWidgets::Uvec3Property("Boxes", value, 1, 10);
            EditorWidgets::EndPropertyTable();
        }
    });
    const auto property{Path().Str("Table").Str("Boxes")};
    Gui.EnterText(property.Str("X").Str("##value"), "0");
    Gui.EnterText(property.Str("Y").Str("##value"), "7");
    Gui.EnterText(property.Str("Z").Str("##value"), "50");
    EXPECT_EQ(value, glm::uvec3(1, 7, 10));
}

TEST_F(EditorWidgetsTest, TextPropertyIsAppliedOnEnter) {
    std::string text{"before"};
    Show([&] {
        if (EditorWidgets::BeginPropertyTable("Table")) {
            EditorWidgets::TextProperty("Text", text);
            EditorWidgets::EndPropertyTable();
        }
    });
    Gui.EnterText(Path().Str("Table").Str("Text").Str("##value"), "after");
    EXPECT_EQ(text, "after");
}

TEST_F(EditorWidgetsTest, TextPropertyAcceptsTextsLongerThanTheField) {
    std::string text(1000, 'a');
    Show([&] {
        if (EditorWidgets::BeginPropertyTable("Table")) {
            EditorWidgets::TextProperty("Text", text);
            EditorWidgets::EndPropertyTable();
        }
    });
    EXPECT_EQ(text.size(), 1000u) << "the text must not change until it is edited";
}

TEST_F(EditorWidgetsTest, OtherPropertiesCanBeDrawn) {
    glm::vec3 color{0.1f, 0.2f, 0.3f};
    Show([&] {
        if (EditorWidgets::BeginPropertyTable("Table")) {
            EXPECT_FALSE(EditorWidgets::ColorProperty("Color", color));
            EditorWidgets::ReadOnlyProperty("Read only", "value");
            EditorWidgets::EndPropertyTable();
        }
        EditorWidgets::InlineIcon(EditorWidgets::Icon::Info, EditorTheme::Colors::Info);
        EditorWidgets::EmptyState("Nothing here");
    });
    EXPECT_VEC3_NEAR(color, glm::vec3(0.1f, 0.2f, 0.3f), 0.f);
}

TEST_F(EditorWidgetsTest, ComponentSectionsCanBeCollapsed) {
    bool isOpen{};
    Show([&] {
        isOpen = EditorWidgets::BeginComponent("Section", EditorWidgets::Icon::Mesh, EditorTheme::Colors::Mesh);
        if (isOpen) {
            EditorWidgets::EndComponent();
        }
    });
    EXPECT_TRUE(isOpen) << "sections are open by default";
    Gui.Activate(Path().Str("Section"));
    EXPECT_FALSE(isOpen);
    Gui.Activate(Path().Str("Section"));
    EXPECT_TRUE(isOpen);
}

TEST_F(EditorWidgetsTest, ComponentSectionsCanBeRemoved) {
    int removals{0};
    Show([&] {
        bool removeRequested{true};
        if (EditorWidgets::BeginComponent("Section", EditorWidgets::Icon::Mesh, EditorTheme::Colors::Mesh, &removeRequested)) {
            EditorWidgets::EndComponent();
        }
        removals += removeRequested ? 1 : 0;
    });
    EXPECT_EQ(removals, 0);
    // The options button is inside the tree node scope.
    Gui.Activate(Path().Str("Section").Str("Section").Str("##options"));
    Gui.ChooseMenuItem("Remove component");
    EXPECT_EQ(removals, 1);
}

TEST_F(EditorWidgetsTest, SearchFieldEditsTheBuffer) {
    char buffer[32]{};
    bool wasChanged{false};
    Show([&] { wasChanged |= EditorWidgets::SearchField("Search", buffer); });
    EXPECT_FALSE(wasChanged);
    Gui.EnterText(Path().Str("Search").Str("##search"), "cube");
    EXPECT_STREQ(buffer, "cube");
    EXPECT_TRUE(wasChanged);
}

TEST_F(EditorWidgetsTest, SearchFieldCanBeCleared) {
    char buffer[32]{"cube"};
    Show([&] { EditorWidgets::SearchField("Search", buffer); });
    Gui.Activate(Path().Str("Search").Str("x"));
    EXPECT_STREQ(buffer, "");
}

TEST_F(EditorWidgetsTest, SearchFieldRespectsTheBufferSize) {
    char buffer[8]{};
    Show([&] { EditorWidgets::SearchField("Search", buffer); });
    Gui.EnterText(Path().Str("Search").Str("##search"), "a very long search");
    EXPECT_EQ(std::string{buffer}.size(), 7u);
}

// ---------------------------------------------------------------------------------------------------------------------
// EditorTheme
// ---------------------------------------------------------------------------------------------------------------------

TEST(EditorTheme, LoadsTheFonts) {
    const ImGuiHarness gui{};
    EditorTheme::LoadFonts();
    const auto& fonts{EditorTheme::GetFonts()};
    ASSERT_NE(fonts.Regular, nullptr);
    ASSERT_NE(fonts.Mono, nullptr);
    EXPECT_NE(fonts.Regular, fonts.Mono);
    EXPECT_EQ(ImGui::GetIO().Fonts->Fonts[0], fonts.Regular) << "the first font is ImGui's default";
}

TEST(EditorTheme, AppliesTheColors) {
    const ImGuiHarness gui{};
    EditorTheme::Apply(1.f);
    const auto& style{ImGui::GetStyle()};
    EXPECT_EQ(style.Colors[ImGuiCol_Text].x, EditorTheme::Colors::Text.x);
    EXPECT_EQ(style.Colors[ImGuiCol_WindowBg].x, EditorTheme::Colors::Background.x);
    EXPECT_EQ(style.Colors[ImGuiCol_CheckMark].z, EditorTheme::Colors::Accent.z);
}

TEST(EditorTheme, ScalesWithTheMonitorDpi) {
    const ImGuiHarness gui{};
    EditorTheme::Apply(1.f);
    const auto padding{ImGui::GetStyle().WindowPadding};
    EXPECT_FLOAT_EQ(ImGui::GetStyle().FontScaleDpi, 1.f);
    EditorTheme::Apply(2.f);
    EXPECT_FLOAT_EQ(ImGui::GetStyle().WindowPadding.x, padding.x * 2.f);
    EXPECT_FLOAT_EQ(ImGui::GetStyle().FontScaleDpi, 2.f);
}

TEST(EditorTheme, ApplyingTwiceDoesNotAccumulate) {
    const ImGuiHarness gui{};
    EditorTheme::Apply(1.5f);
    const auto style{ImGui::GetStyle()};
    EditorTheme::Apply(1.5f);
    EXPECT_FLOAT_EQ(ImGui::GetStyle().WindowPadding.x, style.WindowPadding.x);
    EXPECT_FLOAT_EQ(ImGui::GetStyle().WindowMinSize.x, style.WindowMinSize.x) << "not set explicitly by the theme";
}

TEST(EditorTheme, CanGoBackToTheNormalDpi) {
    const ImGuiHarness gui{};
    EditorTheme::Apply(2.f);
    EditorTheme::Apply(1.f);
    EXPECT_FLOAT_EQ(ImGui::GetStyle().FontScaleDpi, 1.f);
}

TEST(EditorTheme, IgnoresAnInvalidDpiScale) {
    const ImGuiHarness gui{};
    EditorTheme::Apply(1.f);
    const auto padding{ImGui::GetStyle().WindowPadding};
    EditorTheme::Apply(0.f);
    EXPECT_FLOAT_EQ(ImGui::GetStyle().WindowPadding.x, padding.x);
}

TEST_F(EditorWidgetsTest, RotationPropertyKeepsTheDegreesThatWereWritten) {
    glm::quat rotation{glm::quat::wxyz(1.f, 0.f, 0.f, 0.f)};
    Show([&] {
        if (EditorWidgets::BeginPropertyTable("Table")) {
            EditorWidgets::RotationProperty("Rotation", rotation);
            EditorWidgets::EndPropertyTable();
        }
    });
    const auto property{Path().Str("Table").Str("Rotation")};
    // Around Y the degrees found from a rotation go only from -90 to 90: from 120 they would come back as others, and the next
    // number that is written would be put beside those.
    Gui.EnterText(property.Str("Y").Str("##value"), "120");
    Gui.EnterText(property.Str("X").Str("##value"), "10");
    EXPECT_ROTATION_NEAR(rotation, glm::quat{glm::radians(glm::vec3(10.f, 120.f, 0.f))}, 1.e-5f);
}

TEST_F(EditorWidgetsTest, RotationPropertyShowsARotationThatWasChangedElsewhere) {
    glm::quat rotation{glm::quat::wxyz(1.f, 0.f, 0.f, 0.f)};
    Show([&] {
        if (EditorWidgets::BeginPropertyTable("Table")) {
            EditorWidgets::RotationProperty("Rotation", rotation);
            EditorWidgets::EndPropertyTable();
        }
    });
    const auto property{Path().Str("Table").Str("Rotation")};
    Gui.EnterText(property.Str("X").Str("##value"), "10");
    rotation = glm::quat{glm::radians(glm::vec3{40.f, 0.f, 0.f})};
    Gui.Frame(2);
    Gui.EnterText(property.Str("Z").Str("##value"), "5");
    EXPECT_ROTATION_NEAR(rotation, glm::quat{glm::radians(glm::vec3(40.f, 0.f, 5.f))}, 1.e-4f);
}
