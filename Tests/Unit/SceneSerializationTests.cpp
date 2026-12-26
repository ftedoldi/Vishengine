// What a scene file has, and what comes back from it. See Docs/Serialization.md.

#include "Camera/CameraFactory.h"
#include "Components/BoundingBox.h"
#include "Components/Camera/Camera.h"
#include "Components/Lights/DirectionalLight.h"
#include "Components/Lights/PointLight.h"
#include "Components/Name.h"
#include "Components/NotSavedTag.h"
#include "Components/Physics/BoxCollider.h"
#include "Components/Physics/Cloth.h"
#include "Components/Physics/PhysicsEffectTag.h"
#include "Components/Physics/Rope.h"
#include "Components/Projections.h"
#include "Components/Relationship.h"
#include "Components/Transforms/RelativeTransform.h"
#include "Components/Transforms/TransformDirtyFlag.h"
#include "Components/Transforms/ViewTransform.h"
#include "Components/Transforms/WorldTransform.h"
#include "Coordinates/Transform.h"
#include "Core/Factories/LightFactory.h"
#include "Core/Factories/PhysicsFactory.h"
#include "Core/Reflection/EngineReflection.h"
#include "Core/Reflection/Reflection.h"
#include "Core/Reflection/Registration.h"
#include "Core/Serialization/SceneFile.h"
#include "Core/Serialization/SceneReader.h"
#include "Core/Serialization/SceneWriter.h"
#include "Core/TransformUtils.h"
#include "Resources/FogSettings.h"
#include "Resources/ImageSettings.h"
#include "Resources/PhysicsSettings.h"
#include "Resources/SkySettings.h"
#include "Support/GlmTesting.h"
#include "Support/LogTesting.h"
#include "Support/TempDirectory.h"

#include <entt/entt.hpp>
#include <gtest/gtest.h>

#include <cstdint>
#include <filesystem>
#include <format>
#include <limits>
#include <ranges>
#include <string>
#include <string_view>
#include <vector>

namespace {

enum class Mood : uint8_t {
    Calm,
    Angry,
};

// Stands in for a component of a game: the engine does not know it. A field for each type that can be saved.
struct Creature {
    bool IsAwake{true};
    float Speed{1.5f};
    uint32_t Lives{3};
    int32_t Score{-7};
    glm::vec2 Size{1.f, 2.f};
    glm::vec3 Home{1.f, 2.f, 3.f};
    glm::vec4 Tint{0.1f, 0.2f, 0.3f, 0.4f};
    glm::uvec2 Cell{4, 5};
    glm::uvec3 Block{6, 7, 8};
    glm::quat Heading{glm::quat::wxyz(1.f, 0.f, 0.f, 0.f)};
    std::string Nickname{"Bo"};
    Mood Temper{Mood::Calm};
    entt::entity Friend{entt::null};
    Transform Den{};
};

// Has a field that no file can have.
struct Hoard {
    float Weight{2.f};
    std::vector<int> Coins{1, 2};
};

class SceneSerializationTest : public testing::Test {
protected:
    SceneSerializationTest() {
        VE::Reflection::RegisterEngineComponents();
        VE::Reflection::RegisterComponent<Creature>();
        VE::Reflection::RegisterComponent<Hoard>();
        Log::Clear();
    }

    // The descriptions are global: taken away so that they do not reach other tests.
    ~SceneSerializationTest() override { entt::meta_reset(); }

    entt::entity MakeNamed(const std::string_view name, const Transform& transform = Transform{}, const entt::entity parent = entt::null) {
        const auto entity{Scene.create()};
        Scene.emplace<Name>(entity, std::string{name});
        TransformUtils::AddTransform(Scene, entity, transform, parent);
        return entity;
    }

    [[nodiscard]] std::string Write() const {
        const auto text{VE::Serialization::WriteScene(Scene)};
        EXPECT_TRUE(text.has_value()) << text.error_or("");
        return text.value_or("");
    }

    void Read(const std::string& text) {
        const auto result{VE::Serialization::ReadScene(Loaded, text)};
        EXPECT_TRUE(result.has_value()) << result.error_or("");
    }

    [[nodiscard]] std::string ErrorOf(const std::string& text) {
        const auto result{VE::Serialization::ReadScene(Loaded, text)};
        return result.error_or("no error");
    }

    // A scene of one entity with these components.
    void ReadEntity(const std::string_view components) {
        Read(std::format(R"({{"Version": 1, "Entities": [{{"Id": 0, "Components": {{{}}}}}]}})", components));
    }

    // Null when no loaded entity, or more than one, has that name.
    [[nodiscard]] entt::entity Find(const std::string_view name) const {
        auto found{entt::entity{entt::null}};
        for (const auto [entity, component] : Loaded.view<const Name>().each()) {
            if (component.Value == name) {
                EXPECT_TRUE(found == entt::null) << "two are called " << name;
                found = entity;
            }
        }
        EXPECT_FALSE(found == entt::null) << "none is called " << name;
        return found;
    }

    template<typename Component>
    [[nodiscard]] const Component& TheLoaded() const {
        const auto view{Loaded.view<const Component>()};
        EXPECT_EQ(view.size(), 1u);
        return view.template get<const Component>(*view.begin());
    }

    entt::registry Scene{};
    entt::registry Loaded{};
};

}

#pragma region Writing

TEST_F(SceneSerializationTest, TheEntitiesAreGivenInTheOrderInWhichTheyWereWritten) {
    const auto parent{MakeNamed("Crane")};
    MakeNamed("Lamp");
    MakeNamed("Hook", Transform{}, parent);
    const auto written{VE::Serialization::CollectSceneEntities(Scene)};
    const auto read{VE::Serialization::ReadScene(Loaded, Write())};
    ASSERT_TRUE(read.has_value());
    ASSERT_EQ(read->size(), written.size());
    for (const auto& [before, after] : std::views::zip(written, *read)) {
        EXPECT_EQ(Scene.get<const Name>(before).Value, Loaded.get<const Name>(after).Value);
    }
}

TEST_F(SceneSerializationTest, WritesTheComponentsByName) {
    PhysicsFactory::AddRope(Scene, MakeNamed("Crane", Transform{glm::vec3{0.f, 5.f, 0.5f}}), Rope{.Length = 3.f, .Segments = 10});
    EXPECT_EQ(Write(), R"({
    "Version": 1,
    "Entities": [
        {
            "Id": 0,
            "Components": {
                "Name": {
                    "Value": "Crane"
                },
                "Relationship": {
                    "Parent": null
                },
                "RelativeTransform": {
                    "Value": {
                        "Position": [0.0, 5.0, 0.5],
                        "Rotation": [0.0, 0.0, 0.0, 1.0],
                        "Scale": [1.0, 1.0, 1.0]
                    }
                },
                "Rope": {
                    "Length": 3.0,
                    "Segments": 10,
                    "Mass": 0.5,
                    "Compliance": 0.0,
                    "Radius": 0.02,
                    "CollidesWithItself": false
                }
            }
        }
    ]
}
)");
}

TEST_F(SceneSerializationTest, AnEmptySceneIsAScene) {
    Read(Write());
    EXPECT_EQ(Loaded.view<entt::entity>().size(), 0u);
}

TEST_F(SceneSerializationTest, DoesNotWriteWhatTheApplicationMade) {
    const auto camera{MakeNamed("Camera of the editor")};
    Scene.emplace<NotSavedTag>(camera);
    MakeNamed("Lamp on the camera", Transform{}, camera);
    MakeNamed("Crane");
    Read(Write());
    EXPECT_EQ(TheLoaded<Name>().Value, "Crane");
}

TEST_F(SceneSerializationTest, DoesNotWriteWhatHasNothingToSave) {
    Scene.emplace<WorldTransform>(Scene.create());
    Read(Write());
    EXPECT_EQ(Loaded.view<entt::entity>().size(), 0u);
}

TEST_F(SceneSerializationTest, EveryFieldThatTheEngineRegistersCanBeWritten) {
    // Only the ones of the engine: Hoard has one that cannot.
    entt::meta_reset();
    VE::Reflection::RegisterEngineComponents();
    Scene.ctx().emplace<PhysicsSettings>();
    std::size_t count{0};
    for (auto&& [_, type] : entt::resolve()) {
        // An entity for each: some cannot be together.
        count += VE::Reflection::Add(Scene, Scene.create(), type) ? 1 : 0;
    }
    EXPECT_GT(count, 10u);
    static_cast<void>(Write());
    EXPECT_EQ(LogTesting::Messages(LogLevel::Warning), std::vector<std::string>{}) << "a field of a new type needs its place in FieldValues.cpp, or to be derived";
}

TEST_F(SceneSerializationTest, SaysWhichFieldCannotBeWrittenAndWritesTheOthers) {
    Scene.emplace<Hoard>(Scene.create(), Hoard{.Weight = 9.f});
    const auto text{Write()};
    EXPECT_EQ(LogTesting::Messages(LogLevel::Warning), std::vector<std::string>{"Hoard.Coins is not saved: its value cannot be written"});
    Read(text);
    EXPECT_EQ(TheLoaded<Hoard>().Weight, 9.f);
}

TEST_F(SceneSerializationTest, ANumberThatIsNotOneDoesNotKeepTheSceneFromBeingSaved) {
    Scene.emplace<Creature>(Scene.create(), Creature{.Speed = std::numeric_limits<float>::quiet_NaN(), .Lives = 8});
    Read(Write());
    EXPECT_EQ(TheLoaded<Creature>().Speed, 1.5f) << "the default";
    EXPECT_EQ(TheLoaded<Creature>().Lives, 8u);
}

TEST_F(SceneSerializationTest, ANameThatIsNotUnicodeDoesNotKeepTheSceneFromBeingSaved) {
    // The first half of an e with an accent, as a name that was cut leaves it.
    MakeNamed("Caff\xC3");
    Read(Write());
    EXPECT_EQ(TheLoaded<Name>().Value, "Caff\xC3");
}

#pragma endregion

#pragma region Reading what was written

TEST_F(SceneSerializationTest, EveryKindOfFieldComesBackTheSame) {
    const auto bear{MakeNamed("Bear")};
    const Creature written{.IsAwake = false,
                           .Speed = 0.1f,
                           .Lives = 4'000'000'000,
                           .Score = -2'000'000'000,
                           .Size = {1.e-7f, 1.e20f},
                           .Home = {-0.3f, 1.f / 3.f, 7.f},
                           .Tint = {1.f, 0.7f, 0.6f, 0.5f},
                           .Cell = {0, 9},
                           .Block = {1, 2, 3},
                           .Heading = glm::angleAxis(1.f, glm::vec3{0.f, 1.f, 0.f}),
                           .Nickname = "Orso \"Bruno\" \xC3\xA8\n",
                           .Temper = Mood::Angry,
                           .Friend = bear,
                           .Den = Transform{glm::vec3{1.f, 0.f, 0.f}, glm::angleAxis(2.f, glm::vec3{1.f, 0.f, 0.f}), 3.f}};
    Scene.emplace<Creature>(MakeNamed("Wolf"), written);
    Read(Write());
    EXPECT_TRUE(LogTesting::Messages(LogLevel::Warning).empty());
    const auto& read{TheLoaded<Creature>()};
    EXPECT_EQ(read.IsAwake, written.IsAwake);
    EXPECT_EQ(read.Speed, written.Speed);
    EXPECT_EQ(read.Lives, written.Lives);
    EXPECT_EQ(read.Score, written.Score);
    EXPECT_EQ(read.Size, written.Size);
    EXPECT_EQ(read.Home, written.Home);
    EXPECT_EQ(read.Tint, written.Tint);
    EXPECT_EQ(read.Cell, written.Cell);
    EXPECT_EQ(read.Block, written.Block);
    EXPECT_EQ(read.Heading, written.Heading);
    EXPECT_EQ(read.Nickname, written.Nickname);
    EXPECT_EQ(read.Temper, written.Temper);
    EXPECT_EQ(read.Friend, Find("Bear"));
    EXPECT_EQ(read.Den.Position, written.Den.Position);
    EXPECT_EQ(read.Den.Rotation, written.Den.Rotation);
    EXPECT_EQ(read.Den.Scale, written.Den.Scale);
}

TEST_F(SceneSerializationTest, TheHierarchyComesBackWithItsOrder) {
    const auto crane{MakeNamed("Crane", Transform{glm::vec3{1.f, 0.f, 0.f}})};
    const auto arm{MakeNamed("Arm", Transform{glm::vec3{0.f, 2.f, 0.f}}, crane)};
    MakeNamed("Hook", Transform{}, arm);
    MakeNamed("Cabin", Transform{}, crane);
    Read(Write());
    const auto& children{Loaded.get<Relationship>(Find("Crane")).Children};
    EXPECT_EQ(children, (std::vector{Find("Arm"), Find("Cabin")}));
    EXPECT_EQ(Loaded.get<Relationship>(Find("Hook")).Parent, Find("Arm"));
    EXPECT_EQ(Loaded.get<RelativeTransform>(Find("Arm")).Value.Position, glm::vec3(0.f, 2.f, 0.f));
    EXPECT_TRUE(Loaded.all_of<TransformDirtyFlag>(Find("Arm"))) << "the TransformSystem places it";
}

TEST_F(SceneSerializationTest, WritingWhatWasReadGivesTheSameText) {
    const auto crane{MakeNamed("Crane")};
    PhysicsFactory::AddRope(Scene, MakeNamed("Rope", Transform{glm::vec3{0.3f}}, crane));
    LightFactory::AddPointLight(Scene, MakeNamed("Lamp", Transform{}, crane));
    PhysicsFactory::AddBoxCollider(Scene, MakeNamed("Box"));
    const auto text{Write()};
    // Not into an empty registry: the entities of the file get other identifiers.
    static_cast<void>(Loaded.create());
    Read(text);
    EXPECT_EQ(VE::Serialization::WriteScene(Loaded), text);
}

TEST_F(SceneSerializationTest, AnObjectComesBackWithWhatItsFactoryGives) {
    PhysicsFactory::AddSphereCollider(Scene, MakeNamed("Ball"), {.Radius = 2.f});
    Read(Write());
    const auto ball{Find("Ball")};
    ASSERT_TRUE((Loaded.all_of<BoundingBox, WorldTransform, TransformDirtyFlag>(ball)));
    EXPECT_VEC3_NEAR(Loaded.get<BoundingBox>(ball).Box.Max, glm::vec3{2.f}, 0.f) << "as large as the sphere of the file";
}

TEST_F(SceneSerializationTest, ACameraComesBackWithWhatItNeedsToBeSeenThrough) {
    CameraFactory::AddCamera(Scene, MakeNamed("Balcony", Transform{glm::vec3{0.f, 3.f, 0.f}}), {.Type = CameraType::Orthographic, .FovDegrees = 60.f});
    Read(Write());
    const auto camera{Find("Balcony")};
    ASSERT_TRUE((Loaded.all_of<Camera, ViewTransform, Projection>(camera)));
    EXPECT_EQ(Loaded.get<Camera>(camera).Type, CameraType::Orthographic);
    EXPECT_EQ(Loaded.get<Camera>(camera).FovDegrees, 60.f);
    EXPECT_EQ(Loaded.get<RelativeTransform>(camera).Value.Position, glm::vec3(0.f, 3.f, 0.f));
}

TEST_F(SceneSerializationTest, ADirectionalLightComesBackWithItsDirection) {
    const auto sun{MakeNamed("Sun", Transform{glm::vec3{0.f}, glm::angleAxis(0.7f, glm::vec3{1.f, 0.f, 0.f})})};
    LightFactory::AddDirectionalLight(Scene, sun);
    Scene.get<DirectionalLight>(sun).Diffuse = {1.f, 0.9f, 0.8f};
    Read(Write());
    const auto loadedSun{Find("Sun")};
    ASSERT_TRUE((Loaded.all_of<DirectionalLight, WorldTransform>(loadedSun)));
    EXPECT_EQ(Loaded.get<DirectionalLight>(loadedSun).Diffuse, glm::vec3(1.f, 0.9f, 0.8f));
    EXPECT_ROTATION_NEAR(Loaded.get<RelativeTransform>(loadedSun).Value.Rotation, glm::angleAxis(0.7f, glm::vec3(1.f, 0.f, 0.f)), 1.e-6f);
}

TEST_F(SceneSerializationTest, AddsToWhatTheRegistryHas) {
    MakeNamed("Crane");
    const auto text{Write()};
    Read(text);
    Read(text);
    EXPECT_EQ(Loaded.view<Name>().size(), 2u);
}

#pragma endregion

#pragma region Reading what was written by hand, or by another version

TEST_F(SceneSerializationTest, AFieldThatIsNotInTheFileIsAsTheInspectorAddsIt) {
    ReadEntity(R"("PointLight": {"Linear": 0.5})");
    EXPECT_EQ(TheLoaded<PointLight>().Linear, 0.5f);
    EXPECT_EQ(TheLoaded<PointLight>().Diffuse, glm::vec3{1.f}) << "a light that is added is white";
}

TEST_F(SceneSerializationTest, SkipsWhatItDoesNotKnow) {
    ReadEntity(R"("Dragon": {"Fire": 1}, "Rope": {"Knots": 2, "Length": 4})");
    EXPECT_EQ(TheLoaded<Rope>().Length, 4.f);
    EXPECT_EQ(LogTesting::Messages(LogLevel::Warning), (std::vector<std::string>{"The component Dragon of the entity 0 is not loaded: this program does not have it",
                                                                                 "Rope has no field Knots to load"}));
}

TEST_F(SceneSerializationTest, SkipsAValueOfAnotherType) {
    ReadEntity(R"("Rope": {"Length": "long", "Segments": -1, "Mass": 2, "CollidesWithItself": 1})");
    EXPECT_EQ(TheLoaded<Rope>().Length, Rope{}.Length);
    EXPECT_EQ(TheLoaded<Rope>().Segments, Rope{}.Segments);
    EXPECT_EQ(TheLoaded<Rope>().Mass, 2.f) << "a whole number is a number";
    EXPECT_FALSE(TheLoaded<Rope>().CollidesWithItself);
    EXPECT_EQ(LogTesting::Messages(LogLevel::Warning).size(), 3u);
}

TEST_F(SceneSerializationTest, SkipsVectorsAndNamesThatAreWrong) {
    ReadEntity(R"("Cloth": {"Size": [1], "Segments": [2, 3, 4], "Pins": "Everywhere"})");
    EXPECT_EQ(TheLoaded<Cloth>().Size, Cloth{}.Size);
    EXPECT_EQ(TheLoaded<Cloth>().Segments, Cloth{}.Segments);
    EXPECT_EQ(TheLoaded<Cloth>().Pins, Cloth{}.Pins);
}

TEST_F(SceneSerializationTest, KeepsTheFieldsInsideTheLimitsOfTheInspector) {
    ReadEntity(R"("Cloth": {"Segments": [0, 5], "Mass": -1})");
    EXPECT_EQ(TheLoaded<Cloth>().Segments, glm::uvec2(1, 5)) << "the physics cannot make a cloth of no squares";
    EXPECT_EQ(TheLoaded<Cloth>().Mass, 0.001f);
}

TEST_F(SceneSerializationTest, AFieldStaysBelowTheOtherThatTheFileGives) {
    // The near plane comes first, and is far beyond the default far plane: what counts is the one of the file.
    ReadEntity(R"("Camera": {"NearPlaneZDistance": 500, "FarPlaneZDistance": 1000})");
    EXPECT_EQ(TheLoaded<Camera>().NearPlaneZDistance, 500.f);
    EXPECT_EQ(TheLoaded<Camera>().FarPlaneZDistance, 1000.f);
    EXPECT_TRUE(LogTesting::Messages(LogLevel::Warning).empty());
}

TEST_F(SceneSerializationTest, TwoFieldsThatCrossInTheFileAreSetApart) {
    ReadEntity(R"("Camera": {"NearPlaneZDistance": 50, "FarPlaneZDistance": 20})");
    EXPECT_LT(TheLoaded<Camera>().NearPlaneZDistance, TheLoaded<Camera>().FarPlaneZDistance);
    EXPECT_EQ(TheLoaded<Camera>().FarPlaneZDistance, 20.f);
    EXPECT_EQ(LogTesting::Messages(LogLevel::Warning).size(), 1u);
}

TEST_F(SceneSerializationTest, AFieldIsFoundByTheNameThatItHadBefore) {
    ReadEntity(R"("BoxCollider": {"HalfSize": [1, 2, 3]})");
    EXPECT_EQ(TheLoaded<BoxCollider>().HalfExtents, glm::vec3(1.f, 2.f, 3.f));
    EXPECT_TRUE(LogTesting::Messages(LogLevel::Warning).empty());
}

TEST_F(SceneSerializationTest, TheScaleHasANumberForEachAxis) {
    ReadEntity(R"("RelativeTransform": {"Value": {"Scale": [1, 2, 0.5]}})");
    EXPECT_EQ(TheLoaded<RelativeTransform>().Value.Scale, glm::vec3(1.f, 2.f, 0.5f));
}

TEST_F(SceneSerializationTest, ANumberInPlaceOfAVectorIsInEveryPlace) {
    // As the scale was written when it was the same along every axis.
    ReadEntity(R"("RelativeTransform": {"Value": {"Scale": 2.5}})");
    EXPECT_EQ(TheLoaded<RelativeTransform>().Value.Scale, glm::vec3{2.5f});
    EXPECT_TRUE(LogTesting::Messages(LogLevel::Warning).empty());
}

// The inspector does not make a negative scale, but a file can have one: a smallest scale would change it.
TEST_F(SceneSerializationTest, AMirroredObjectComesBackTheSame) {
    MakeNamed("Left hand", Transform{glm::vec3{1.f}, glm::quat{0.f, 0.f, 0.f, 1.f}, -0.01f});
    Read(Write());
    EXPECT_EQ(Loaded.get<const RelativeTransform>(Find("Left hand")).Value.Scale, glm::vec3{-0.01f});
    EXPECT_TRUE(LogTesting::Messages(LogLevel::Warning).empty());
}

TEST_F(SceneSerializationTest, ANumberIsNotARotation) {
    ReadEntity(R"("RelativeTransform": {"Value": {"Rotation": 90, "Scale": 2}})");
    EXPECT_EQ(TheLoaded<RelativeTransform>().Value.Rotation, RelativeTransform{}.Value.Rotation);
    EXPECT_EQ(TheLoaded<RelativeTransform>().Value.Scale, glm::vec3{2.f});
}

TEST_F(SceneSerializationTest, ARotationIsNormalized) {
    ReadEntity(R"("RelativeTransform": {"Value": {"Rotation": [0, 2, 0, 2]}})");
    EXPECT_ROTATION_NEAR(TheLoaded<RelativeTransform>().Value.Rotation, glm::angleAxis(glm::radians(90.f), glm::vec3(0.f, 1.f, 0.f)), 1.e-6f);
}

TEST_F(SceneSerializationTest, ARotationThatIsOneStaysTheSameToTheLastBit) {
    // As a model gives them: the length is 1 but for a rounding.
    std::vector<glm::quat> rotations{};
    for (auto i{0}; i < 100; ++i) {
        const auto angle{static_cast<float>(i) * 0.37f};
        rotations.push_back(glm::angleAxis(angle, glm::normalize(glm::vec3{1.f, angle, 0.3f})) * glm::angleAxis(angle * 1.7f, glm::vec3{0.f, 0.f, 1.f}));
        MakeNamed(std::format("Node {}", i), Transform{glm::vec3{0.f}, rotations.back()});
    }
    Read(Write());
    for (auto i{0uz}; i < rotations.size(); ++i) {
        EXPECT_EQ(Loaded.get<RelativeTransform>(Find(std::format("Node {}", i))).Value.Rotation, rotations[i]);
    }
}

TEST_F(SceneSerializationTest, TheOrderOfTheComponentsDoesNotMatter) {
    // Only what is made of particles can be an effect.
    ReadEntity(R"("PhysicsEffectTag": {}, "Rope": {})");
    EXPECT_EQ(Loaded.view<PhysicsEffectTag>().size(), 1u);
    EXPECT_TRUE(LogTesting::Messages(LogLevel::Warning).empty());
}

TEST_F(SceneSerializationTest, SkipsAComponentThatCannotBeWithTheOthers) {
    ReadEntity(R"("Rope": {}, "Cloth": {})");
    EXPECT_EQ(Loaded.view<Rope>().size(), 1u);
    EXPECT_EQ(Loaded.view<Cloth>().size(), 0u);
    EXPECT_EQ(LogTesting::Messages(LogLevel::Warning).size(), 1u);
}

TEST_F(SceneSerializationTest, AChildCanComeBeforeItsParent) {
    Read(R"({"Version": 1, "Entities": [
        {"Id": 7, "Components": {"Name": {"Value": "Hook"}, "Relationship": {"Parent": 2}}},
        {"Id": 2, "Components": {"Name": {"Value": "Crane"}}}]})");
    EXPECT_EQ(Loaded.get<Relationship>(Find("Hook")).Parent, Find("Crane"));
    EXPECT_EQ(Loaded.get<Relationship>(Find("Crane")).Children, std::vector{Find("Hook")});
}

TEST_F(SceneSerializationTest, AnEntityIsNotItsOwnAncestor) {
    Read(R"({"Version": 1, "Entities": [
        {"Id": 0, "Components": {"Name": {"Value": "Chicken"}, "Relationship": {"Parent": 1}}},
        {"Id": 1, "Components": {"Name": {"Value": "Egg"}, "Relationship": {"Parent": 0}}}]})");
    EXPECT_EQ(Loaded.get<Relationship>(Find("Chicken")).Parent, Find("Egg"));
    EXPECT_TRUE(Loaded.get<Relationship>(Find("Egg")).Parent == entt::null) << "a circle would never end";
    EXPECT_EQ(LogTesting::Messages(LogLevel::Warning).size(), 1u);
}

TEST_F(SceneSerializationTest, AParentThatIsNotInTheFileIsNone) {
    ReadEntity(R"("Relationship": {"Parent": 12})");
    EXPECT_TRUE(TheLoaded<Relationship>().Parent == entt::null);
    EXPECT_EQ(LogTesting::Messages(LogLevel::Warning).size(), 1u);
}

TEST_F(SceneSerializationTest, SaysWhereTheTextIsWrong) {
    EXPECT_TRUE(ErrorOf("{\n  \"Version\": 1,\n  oops\n}").starts_with("line 3, column 3: "));
    EXPECT_EQ(Loaded.view<entt::entity>().size(), 0u);
}

TEST_F(SceneSerializationTest, AddsNothingOfATextThatIsNotAScene) {
    EXPECT_EQ(ErrorOf("[1, 2]"), "it is not a scene");
    EXPECT_EQ(ErrorOf(R"({"Version": 2, "Entities": []})"), "it has version 2, and this program reads up to 1");
    EXPECT_EQ(ErrorOf(R"({"Version": 1, "Entities": [{"Id": 0, "Components": {}}, {"Id": 0, "Components": {}}]})"), "two entities have the number 0");
    EXPECT_EQ(ErrorOf(R"({"Version": 1, "Entities": [{"Id": 0, "Components": {}}, {"Components": {}}]})"),
              "the entity in place 1 of the list has no number or no components");
    EXPECT_EQ(Loaded.view<entt::entity>().size(), 0u);
}

#pragma endregion

#pragma region Settings

TEST_F(SceneSerializationTest, TheSettingsOfTheSceneComeBack) {
    Scene.ctx().emplace<PhysicsSettings>(PhysicsSettings{.Gravity = {0.f, -1.62f, 0.f}, .Substeps = 25, .Friction = 0.1f});
    auto& settings{Loaded.ctx().emplace<PhysicsSettings>()};
    Read(Write());
    EXPECT_EQ(settings.Gravity, glm::vec3(0.f, -1.62f, 0.f)) << "in the same place: who has a reference to them sees the change";
    EXPECT_EQ(settings.Substeps, 25u);
    EXPECT_EQ(settings.Friction, 0.1f);
}

TEST_F(SceneSerializationTest, HowTheLightBecomesAnImageComesBack) {
    Scene.ctx().emplace<ImageSettings>(ImageSettings{.Exposure = -1.5f, .Curve = ToneMapping::None});
    const auto& settings{Loaded.ctx().emplace<ImageSettings>()};
    Read(Write());
    EXPECT_EQ(settings.Exposure, -1.5f);
    EXPECT_EQ(settings.Curve, ToneMapping::None);
}

TEST_F(SceneSerializationTest, TheSkyComesBack) {
    Scene.ctx().emplace<SkySettings>(SkySettings{.Kind = SkyKind::Atmosphere, .Color = {0.1f, 0.2f, 0.3f}, .Haze = 4.f});
    const auto& settings{Loaded.ctx().emplace<SkySettings>()};
    Read(Write());
    EXPECT_EQ(settings.Kind, SkyKind::Atmosphere);
    EXPECT_EQ(settings.Color, glm::vec3(0.1f, 0.2f, 0.3f));
    EXPECT_EQ(settings.Haze, 4.f);
}

TEST_F(SceneSerializationTest, TheFogComesBack) {
    Scene.ctx().emplace<FogSettings>(FogSettings{.Density = 0.02f, .Height = -3.f, .HeightFalloff = 0.1f});
    const auto& settings{Loaded.ctx().emplace<FogSettings>()};
    Read(Write());
    EXPECT_EQ(settings.Density, 0.02f);
    EXPECT_EQ(settings.Height, -3.f);
    EXPECT_EQ(settings.HeightFalloff, 0.1f);
}

TEST_F(SceneSerializationTest, ASceneWithoutSettingsHasTheDefaultOnes) {
    const auto& settings{Loaded.ctx().emplace<PhysicsSettings>(PhysicsSettings{.Substeps = 7})};
    const auto text{Write()};
    EXPECT_FALSE(text.contains("Settings"));
    Read(text);
    EXPECT_EQ(settings.Substeps, PhysicsSettings{}.Substeps) << "not the ones of the scene that was open before";
}

TEST_F(SceneSerializationTest, SettingsThatNobodyHasAreNotAdded) {
    Read(Write());
    EXPECT_EQ(Loaded.ctx().find<PhysicsSettings>(), nullptr);
}

TEST_F(SceneSerializationTest, SettingsWrittenByHandStartFromTheDefaults) {
    Loaded.ctx().emplace<PhysicsSettings>().Substeps = 7;
    Read(R"({"Version": 1, "Settings": {"PhysicsSettings": {"Restitution": 9}, "Weather": {}, "Name": {}}, "Entities": []})");
    EXPECT_EQ(Loaded.ctx().get<PhysicsSettings>().Substeps, PhysicsSettings{}.Substeps);
    EXPECT_EQ(Loaded.ctx().get<PhysicsSettings>().Restitution, 1.f) << "inside its limits";
    EXPECT_EQ(LogTesting::Messages(LogLevel::Warning).size(), 3u) << "the limits, a type that nobody registered, a component";
}

#pragma endregion

#pragma region Files

TEST_F(SceneSerializationTest, ASceneGoesThroughAFile) {
    const TempDirectory directory{};
    // In directories that are not there yet, and with a name that is not ASCII.
    const auto path{directory.Path() / "Levels" / "First" / std::filesystem::path{u8"Citt\u00E0.scene"}};
    MakeNamed("Crane");
    EXPECT_TRUE(VE::Serialization::SaveScene(Scene, path).has_value());
    EXPECT_TRUE(VE::Serialization::LoadScene(Loaded, path).has_value());
    EXPECT_EQ(TheLoaded<Name>().Value, "Crane");
}

TEST_F(SceneSerializationTest, SavingAgainTakesThePlaceOfTheFile) {
    const TempDirectory directory{};
    const auto path{directory.Path() / "Level.scene"};
    const auto crane{MakeNamed("Crane")};
    ASSERT_TRUE(VE::Serialization::SaveScene(Scene, path).has_value());
    Scene.get<Name>(crane).Value = "Bridge";
    ASSERT_TRUE(VE::Serialization::SaveScene(Scene, path).has_value());
    ASSERT_TRUE(VE::Serialization::LoadScene(Loaded, path).has_value());
    EXPECT_EQ(TheLoaded<Name>().Value, "Bridge");
    EXPECT_EQ(std::ranges::distance(std::filesystem::directory_iterator{directory.Path()}), 1) << "what it was written in first is gone";
}

TEST_F(SceneSerializationTest, SaysThatAFileCannotBeReadOrWritten) {
    const TempDirectory directory{};
    EXPECT_EQ(VE::Serialization::LoadScene(Loaded, directory.Path() / "Nothing.scene").error_or(""), "the file cannot be read");
    // There is a directory in its place.
    const auto taken{directory.MakeDirectory("Taken.scene")};
    EXPECT_FALSE(VE::Serialization::SaveScene(Scene, taken).has_value());
    EXPECT_TRUE(std::filesystem::is_directory(taken));
    EXPECT_EQ(std::ranges::distance(std::filesystem::directory_iterator{directory.Path()}), 1);
}

TEST_F(SceneSerializationTest, ASceneIsKnownByTheNameOfItsFile) {
    EXPECT_TRUE(VE::Serialization::IsSceneFile("Levels/First.scene"));
    EXPECT_FALSE(VE::Serialization::IsSceneFile("Levels/First.gltf"));
    EXPECT_FALSE(VE::Serialization::IsSceneFile(""));
}

#pragma endregion
