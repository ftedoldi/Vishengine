#include "Support/HeadlessWindowTest.h"

#include "Platform/Paths.h"
#include "Platform/Profiler.h"
#include "Platform/Time.h"
#include "ScopedTimer.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <string>
#include <thread>

// ---------------------------------------------------------------------------------------------------------------------
// Profiler and ScopedTimer. The profiler cannot be cleared, so every test uses its own entry names.
// ---------------------------------------------------------------------------------------------------------------------

namespace {

const Profiler::Entry* FindEntry(const std::string_view name) {
    const auto& entries{Profiler::GetEntries()};
    const auto it{std::ranges::find(entries, name, &Profiler::Entry::Name)};
    return it != entries.end() ? &*it : nullptr;
}

}

TEST(Profiler, TheFirstSampleIsAlsoTheAverage) {
    Profiler::Record("profiler.first", 8.f);
    const auto* const entry{FindEntry("profiler.first")};
    ASSERT_NE(entry, nullptr);
    EXPECT_FLOAT_EQ(entry->LastMilliseconds, 8.f);
    EXPECT_FLOAT_EQ(entry->AverageMilliseconds, 8.f);
}

TEST(Profiler, TheAverageFollowsSlowly) {
    Profiler::Record("profiler.average", 10.f);
    Profiler::Record("profiler.average", 20.f);
    const auto* const entry{FindEntry("profiler.average")};
    EXPECT_FLOAT_EQ(entry->LastMilliseconds, 20.f);
    EXPECT_FLOAT_EQ(entry->AverageMilliseconds, 10.5f);
}

TEST(Profiler, TheAverageConverges) {
    Profiler::Record("profiler.converges", 0.f);
    for (int i{0}; i < 500; ++i) {
        Profiler::Record("profiler.converges", 4.f);
    }
    EXPECT_NEAR(FindEntry("profiler.converges")->AverageMilliseconds, 4.f, 1e-3f);
}

TEST(Profiler, KeepsOneEntryPerNameInOrderOfFirstUse) {
    const auto initialCount{Profiler::GetEntries().size()};
    Profiler::Record("profiler.order.b", 1.f);
    Profiler::Record("profiler.order.a", 1.f);
    Profiler::Record("profiler.order.b", 1.f);
    const auto& entries{Profiler::GetEntries()};
    ASSERT_EQ(entries.size(), initialCount + 2);
    EXPECT_EQ(entries[initialCount].Name, "profiler.order.b");
    EXPECT_EQ(entries[initialCount + 1].Name, "profiler.order.a");
}

TEST(ScopedTimer, RecordsTheDurationOfTheScope) {
    {
        const ScopedTimer timer{"timer.scope"};
        EXPECT_EQ(FindEntry("timer.scope"), nullptr) << "nothing is recorded until the scope ends";
        std::this_thread::sleep_for(std::chrono::milliseconds{20});
    }
    const auto* const entry{FindEntry("timer.scope")};
    ASSERT_NE(entry, nullptr);
    EXPECT_GE(entry->LastMilliseconds, 15.f);
    EXPECT_LT(entry->LastMilliseconds, 5000.f);
}

TEST(ScopedTimer, TheMacroCanBeUsedTwiceInAScope) {
    {
        PROFILE_SCOPE("timer.macro.first");
        PROFILE_SCOPE("timer.macro.second");
    }
    EXPECT_NE(FindEntry("timer.macro.first"), nullptr);
    EXPECT_NE(FindEntry("timer.macro.second"), nullptr);
}

// ---------------------------------------------------------------------------------------------------------------------
// Paths
// ---------------------------------------------------------------------------------------------------------------------

TEST(Paths, ExecutableDirectoryExists) {
    EXPECT_TRUE(std::filesystem::is_directory(Paths::GetExecutableDirectory()));
    EXPECT_TRUE(Paths::GetExecutableDirectory().is_absolute());
}

TEST(Paths, ExecutableDirectoryDoesNotDependOnTheWorkingDirectory) {
    const auto before{Paths::GetExecutableDirectory()};
    const auto workingDirectory{std::filesystem::current_path()};
    std::filesystem::current_path(std::filesystem::temp_directory_path());
    const auto after{Paths::GetExecutableDirectory()};
    std::filesystem::current_path(workingDirectory);
    EXPECT_EQ(before, after);
}

TEST(Paths, FallsBackToTheSourceTree) {
    // The test executable has no Shaders folder next to it.
    EXPECT_TRUE(std::filesystem::equivalent(Paths::GetResourceRoot(), PROJECT_SOURCE_DIR));
}

TEST(Paths, EveryShaderUsedByTheEngineExists) {
    for (const auto* const name : {"vertex.glsl", "fragment.glsl", "ShadowVertex.glsl", "EmptyFrag.glsl", "debug_vertex.glsl", "debug_fragment.glsl", "CullInstances.glsl"}) {
        EXPECT_TRUE(std::filesystem::is_regular_file(Paths::GetShadersDirectory() / name)) << name;
    }
}

TEST(Paths, TheDefaultSceneExists) {
    EXPECT_TRUE(std::filesystem::is_regular_file(Paths::GetAssetsDirectory() / "Default" / "DefaultScene.gltf"));
}

TEST(Paths, TheEditorFontsExist) {
    EXPECT_TRUE(std::filesystem::is_regular_file(Paths::GetFontsDirectory() / "Roboto-Medium.ttf"));
    EXPECT_TRUE(std::filesystem::is_regular_file(Paths::GetFontsDirectory() / "Cousine-Regular.ttf"));
}

TEST(Paths, Utf8RoundTrip) {
    const std::filesystem::path path{u8"Assets/citt\u00E0/\u30E2\u30C7\u30EB.obj"};
    const auto text{Paths::ToUtf8(path)};
    EXPECT_NE(text.find("citt\xC3\xA0"), std::string::npos);
    EXPECT_EQ(Paths::FromUtf8(text), path);
}

// ---------------------------------------------------------------------------------------------------------------------
// Time
// ---------------------------------------------------------------------------------------------------------------------

class TimeTest : public HeadlessWindowTest {};

TEST_F(TimeTest, DeltaTimeIsTheTimeBetweenTwoUpdates) {
    glfwSetTime(10.0);
    Time::UpdateDeltaTime();
    glfwSetTime(10.25);
    Time::UpdateDeltaTime();
    EXPECT_NEAR(Time::GetDeltaTime(), 0.25f, 0.05f);
}

TEST_F(TimeTest, DeltaTimeOnlyChangesOnUpdate) {
    Time::UpdateDeltaTime();
    const float deltaTime{Time::GetDeltaTime()};
    std::this_thread::sleep_for(std::chrono::milliseconds{5});
    EXPECT_EQ(Time::GetDeltaTime(), deltaTime);
}

TEST_F(TimeTest, DeltaTimeStaysAccurateAfterRunningForADay) {
    constexpr double day{24.0 * 60.0 * 60.0};
    glfwSetTime(day);
    Time::UpdateDeltaTime();
    glfwSetTime(day + 0.0166);
    Time::UpdateDeltaTime();
    EXPECT_NEAR(Time::GetDeltaTime(), 0.0166f, 0.0005f);
}
