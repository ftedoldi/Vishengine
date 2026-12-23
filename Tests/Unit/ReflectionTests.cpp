// Reflection and serialization, taught in lessons: lesson 1, a component described once and read by code that does not know
// its type; lesson 2, a component written back through the registry by the same code.

#include "Components/Physics/Cloth.h"
#include "Core/Reflection/Reflection.h"
#include "Core/Reflection/Registration.h"

#include <entt/entt.hpp>
#include <gtest/gtest.h>

#include <cstdint>
#include <format>
#include <string>
#include <string_view>
#include <vector>

using entt::literals::operator""_hs;

namespace {

// Nobody registers it. Not Cloth: the engine registers it, and so do the tests of the editor in this program.
struct NeverRegistered {
    float Value{1.f};
};

// Stands in for a component of the game: the engine does not know it.
struct VE_COMPONENT(.Label = "Yard worker", .Category = VE::Reflection::ComponentCategory::Physics) Worker {
    VE_FIELD(.Label = "Strength left", .Min = 0.f, .Max = 100.f, .Format = "%.1f N")
    float Strength{80.f};
    float Fatigue{0.f};
    float HoursWorked{0.f};
};

// What the engine would write once: the names and the values of the fields of any described component.
std::string DescribeComponent(const entt::meta_any& component) {
    const entt::meta_type type{component.type()};
    std::string text{std::format("{}\n", type.name())};
    for (auto&& [_, field] : type.data()) {
        const entt::meta_any value{field.get(component)};
        if (const auto* number{value.try_cast<float>()}) {
            text += std::format("  {} = {}\n", field.name(), *number);
        } else if (const auto* flag{value.try_cast<bool>()}) {
            text += std::format("  {} = {}\n", field.name(), *flag);
        }
    }
    return text;
}

class ReflectionTest : public testing::Test {
protected:
    ReflectionTest() {
        // What the engine would write for its components.
        entt::meta_factory<Cloth>{}
            .type("Cloth")
            .data<&Cloth::Mass>("Mass")
            .data<&Cloth::Radius>("Radius")
            .data<&Cloth::CollidesWithItself>("CollidesWithItself");
        // What the game would write for its own.
        entt::meta_factory<Worker>{}
            .type("Worker")
            .data<&Worker::Strength>("Strength")
            .data<&Worker::Fatigue>("Fatigue");
    }

    // The descriptions are global: taken away so that they do not reach other tests.
    ~ReflectionTest() override {
        entt::meta_reset<Cloth>();
        entt::meta_reset<Worker>();
    }
};

}

TEST_F(ReflectionTest, DescribesAComponentOfTheEngine) {
    Cloth cloth{};
    EXPECT_EQ(DescribeComponent(entt::forward_as_meta(cloth)), "Cloth\n  Mass = 0.5\n  Radius = 0.02\n  CollidesWithItself = true\n");
}

TEST_F(ReflectionTest, DescribesAComponentOfTheGameWithTheSameCode) {
    Worker worker{};
    EXPECT_EQ(DescribeComponent(entt::forward_as_meta(worker)), "Worker\n  Strength = 80\n  Fatigue = 0\n");
}

TEST_F(ReflectionTest, FindsATypeByItsName) {
    const entt::meta_type type{entt::resolve("Worker"_hs)};
    ASSERT_TRUE(type);
    EXPECT_EQ(type.name(), "Worker");
}

TEST_F(ReflectionTest, ChangesAFieldByItsName) {
    Cloth cloth{};
    EXPECT_TRUE(entt::resolve<Cloth>().data("Mass"_hs).set(cloth, 2.f));
    EXPECT_EQ(cloth.Mass, 2.f);
}

// ---------------------------------------------------------------------------------------------------------------------
// Lesson 2: VE::Reflection::RegisterComponent and VE::Reflection::Replace
// ---------------------------------------------------------------------------------------------------------------------

namespace {

// Stands in for a system that listens, as PhysicsSystem does for Cloth.
struct UpdateListener {
    void OnUpdate(entt::registry&, const entt::entity entity) { Updated.push_back(entity); }

    std::vector<entt::entity> Updated{};
};

class ReplaceTest : public testing::Test {
protected:
    ReplaceTest() {
        VE::Reflection::RegisterComponent<Worker>();
        Registry.on_update<Worker>().connect<&UpdateListener::OnUpdate>(Listener);
    }

    ~ReplaceTest() override { entt::meta_reset<Worker>(); }

    entt::registry Registry{};
    UpdateListener Listener{};
};

}

TEST_F(ReplaceTest, RegistersTheFieldsAndTheReplaceFunction) {
    const entt::meta_type type{entt::resolve("Worker"_hs)};
    ASSERT_TRUE(type);
    EXPECT_TRUE(type.data("Strength"_hs));
    EXPECT_TRUE(type.func(VE::Reflection::ReplaceId));
}

TEST_F(ReplaceTest, ReplacesAComponentWhoseTypeItDoesNotKnow) {
    const auto entity{Registry.create()};
    Registry.emplace<Worker>(entity);

    // What the inspector does: a copy of the component, changed by the name of a field, written back.
    const entt::meta_any original{entt::resolve("Worker"_hs).from_void(Registry.storage<Worker>().value(entity))};
    entt::meta_any edited{original};
    ASSERT_TRUE(edited.type().data("Fatigue"_hs).set(edited, 0.75f));
    EXPECT_EQ(Registry.get<Worker>(entity).Fatigue, 0.f) << "The copy is changed, not the component";

    EXPECT_TRUE(VE::Reflection::Replace(Registry, entity, edited));
    EXPECT_EQ(Registry.get<Worker>(entity).Fatigue, 0.75f);
}

TEST_F(ReplaceTest, WhoListensHearsTheReplacement) {
    const auto entity{Registry.create()};
    Registry.emplace<Worker>(entity);

    EXPECT_TRUE(VE::Reflection::Replace(Registry, entity, entt::meta_any{Worker{.Strength = 50.f}}));
    EXPECT_EQ(Listener.Updated, std::vector{entity});
}

TEST_F(ReplaceTest, DoesNotReplaceATypeThatWasNotRegistered) {
    const auto entity{Registry.create()};
    Registry.emplace<NeverRegistered>(entity);
    EXPECT_FALSE(VE::Reflection::Replace(Registry, entity, entt::meta_any{NeverRegistered{.Value = 2.f}}));
    EXPECT_EQ(Registry.get<NeverRegistered>(entity).Value, 1.f);
}

// ---------------------------------------------------------------------------------------------------------------------
// Lesson 2.2: VE::Reflection::FieldInfo, what the editor needs to know about a field
// ---------------------------------------------------------------------------------------------------------------------

namespace {

class FieldInfoTest : public testing::Test {
protected:
    FieldInfoTest() {
        VE::Reflection::RegisterComponent<Worker>();
    }

    ~FieldInfoTest() override { entt::meta_reset<Worker>(); }

    [[nodiscard]] static const VE::Reflection::FieldInfo* InfoOf(const entt::id_type field) {
        return static_cast<const VE::Reflection::FieldInfo*>(entt::resolve<Worker>().data(field).custom());
    }
};

}

TEST_F(FieldInfoTest, AFieldCarriesTheInfoItIsAnnotatedWith) {
    const auto* const info{InfoOf("Strength"_hs)};
    ASSERT_NE(info, nullptr);
    EXPECT_STREQ(info->Label, "Strength left");
    EXPECT_EQ(info->Max, 100.f);
}

TEST_F(FieldInfoTest, AFieldWithoutAnnotationHasTheDefaultInfo) {
    const auto* const info{InfoOf("Fatigue"_hs)};
    ASSERT_NE(info, nullptr);
    EXPECT_STREQ(info->Label, "Fatigue");
    EXPECT_EQ(info->Max, 0.f);
}

TEST_F(FieldInfoTest, AFieldWithoutALabelIsShownWithTheWordsOfItsName) {
    EXPECT_STREQ(InfoOf("HoursWorked"_hs)->Label, "Hours worked");
}

// ---------------------------------------------------------------------------------------------------------------------
// Lesson 2.3: an enum is described by its values, each registered as a constant with a name
// ---------------------------------------------------------------------------------------------------------------------

namespace {

enum class Shift : uint8_t {
    Day,
    Night,
};

class EnumTest : public testing::Test {
protected:
    EnumTest() { entt::meta_factory<Shift>{}.type("Shift").data<Shift::Day>("Day").data<Shift::Night>("Night"); }

    ~EnumTest() override { entt::meta_reset<Shift>(); }
};

}

TEST_F(EnumTest, FindsAValueByItsName) {
    // get({}): a constant belongs to no object.
    EXPECT_EQ(entt::resolve<Shift>().data("Night"_hs).get({}).cast<Shift>(), Shift::Night);
}

TEST_F(EnumTest, ListsTheValuesInTheOrderTheyWereRegistered) {
    std::vector<std::string_view> names{};
    for (auto&& [_, constant] : entt::resolve<Shift>().data()) {
        names.push_back(constant.name());
    }
    EXPECT_EQ(names, (std::vector<std::string_view>{"Day", "Night"}));
}

TEST_F(EnumTest, TellsWhichNameAValueHas) {
    // What the inspector does to show the value of a field: the constant equal to it.
    const entt::meta_any value{Shift::Night};
    std::string_view name{};
    for (auto&& [_, constant] : entt::resolve<Shift>().data()) {
        if (constant.get({}) == value) {
            name = constant.name();
        }
    }
    EXPECT_EQ(name, "Night");
}

// ---------------------------------------------------------------------------------------------------------------------
// Lesson 2.5: VE::Reflection::ComponentInfo, what the editor needs to know about the whole component
// ---------------------------------------------------------------------------------------------------------------------

namespace {

class ComponentInfoTest : public testing::Test {
protected:
    ComponentInfoTest() {
        VE::Reflection::RegisterComponent<Worker>();
    }

    ~ComponentInfoTest() override { entt::meta_reset<Worker>(); }
};

}

TEST_F(ComponentInfoTest, TheTypeCarriesTheInfoItIsAnnotatedWith) {
    const auto* const info{static_cast<const VE::Reflection::ComponentInfo*>(entt::resolve<Worker>().custom())};
    ASSERT_NE(info, nullptr);
    EXPECT_STREQ(info->Label, "Yard worker");
    EXPECT_EQ(info->Category, VE::Reflection::ComponentCategory::Physics);
}

TEST_F(ComponentInfoTest, TheFirstFieldDoesNotCarryIt) {
    EXPECT_EQ(static_cast<const VE::Reflection::ComponentInfo*>(entt::resolve<Worker>().data("Strength"_hs).custom()), nullptr);
}

// ---------------------------------------------------------------------------------------------------------------------
// Lesson 2.6: VE::Reflection::Remove, for the same reason as Replace
// ---------------------------------------------------------------------------------------------------------------------

namespace {

struct DestroyListener {
    void OnDestroy(entt::registry&, const entt::entity entity) { Destroyed.push_back(entity); }

    std::vector<entt::entity> Destroyed{};
};

class RemoveTest : public testing::Test {
protected:
    RemoveTest() {
        VE::Reflection::RegisterComponent<Worker>();
        Registry.on_destroy<Worker>().connect<&DestroyListener::OnDestroy>(Listener);
    }

    ~RemoveTest() override { entt::meta_reset<Worker>(); }

    entt::registry Registry{};
    DestroyListener Listener{};
};

}

TEST_F(RemoveTest, RemovesAComponentWhoseTypeItKnowsOnlyByName) {
    const auto entity{Registry.create()};
    Registry.emplace<Worker>(entity);
    EXPECT_TRUE(VE::Reflection::Remove(Registry, entity, entt::resolve("Worker"_hs)));
    EXPECT_FALSE(Registry.all_of<Worker>(entity));
}

TEST_F(RemoveTest, WhoListensHearsTheRemoval) {
    const auto entity{Registry.create()};
    Registry.emplace<Worker>(entity);
    EXPECT_TRUE(VE::Reflection::Remove(Registry, entity, entt::resolve<Worker>()));
    EXPECT_EQ(Listener.Destroyed, std::vector{entity});
}

TEST_F(RemoveTest, DoesNotRemoveATypeThatWasNotRegistered) {
    const auto entity{Registry.create()};
    Registry.emplace<NeverRegistered>(entity);
    EXPECT_FALSE(VE::Reflection::Remove(Registry, entity, entt::resolve<NeverRegistered>()));
    EXPECT_TRUE(Registry.all_of<NeverRegistered>(entity));
}

// ---------------------------------------------------------------------------------------------------------------------
// Lesson 2.7: VE::Reflection::ActionInfo, a function of the component offered as a button
// ---------------------------------------------------------------------------------------------------------------------

namespace {

// Its first parameter is a Worker: EnTT calls it on a worker, as a member function.
void Rest(Worker& worker) {
    worker.Fatigue = 0.f;
}

// Needs more than the worker.
void Lift(Worker& worker, const float load) {
    worker.Fatigue += load;
}

class ActionTest : public testing::Test {
protected:
    ActionTest() {
        VE::Reflection::RegisterComponent<Worker>()
            .func<&Rest>("Rest")
            .custom<VE::Reflection::ActionInfo>(VE::Reflection::ActionInfo{.Label = "Rest"})
            .func<&Lift>("Lift")
            .custom<VE::Reflection::ActionInfo>(VE::Reflection::ActionInfo{.Label = "Lift"});
    }

    ~ActionTest() override { entt::meta_reset<Worker>(); }
};

}

TEST_F(ActionTest, IsCalledOnTheComponent) {
    entt::meta_any worker{Worker{.Fatigue = 0.8f}};
    EXPECT_TRUE(entt::resolve<Worker>().func("Rest"_hs).invoke(worker));
    EXPECT_EQ(worker.cast<const Worker&>().Fatigue, 0.f);
}

TEST_F(ActionTest, OnlyTheActionsCarryAnActionInfo) {
    const entt::meta_type type{entt::resolve<Worker>()};
    EXPECT_NE(static_cast<const VE::Reflection::ActionInfo*>(type.func("Rest"_hs).custom()), nullptr);
    EXPECT_EQ(static_cast<const VE::Reflection::ActionInfo*>(type.func(VE::Reflection::ReplaceId).custom()), nullptr);
}

TEST_F(ActionTest, OneThatNeedsMoreThanTheComponentIsNotDone) {
    entt::meta_any worker{Worker{.Fatigue = 0.8f}};
    EXPECT_FALSE(entt::resolve<Worker>().func("Lift"_hs).invoke(worker));
    EXPECT_EQ(worker.cast<const Worker&>().Fatigue, 0.8f);
}

// ---------------------------------------------------------------------------------------------------------------------
// Lesson 2.9: VE::Reflection::Add and CanAdd, through functions registered with the type
// ---------------------------------------------------------------------------------------------------------------------

namespace {

struct ConstructListener {
    void OnConstruct(entt::registry&, const entt::entity entity) { Constructed.push_back(entity); }

    std::vector<entt::entity> Constructed{};
};

class AddTest : public testing::Test {
protected:
    AddTest() {
        VE::Reflection::RegisterComponent<Worker>();
        Registry.on_construct<Worker>().connect<&ConstructListener::OnConstruct>(Listener);
    }

    ~AddTest() override { entt::meta_reset<Worker>(); }

    entt::registry Registry{};
    ConstructListener Listener{};
};

}

TEST_F(AddTest, AddsAComponentWithItsDefaultValues) {
    const auto entity{Registry.create()};
    EXPECT_TRUE(VE::Reflection::Add(Registry, entity, entt::resolve("Worker"_hs)));
    ASSERT_TRUE(Registry.all_of<Worker>(entity));
    EXPECT_EQ(Registry.get<Worker>(entity).Strength, 80.f);
}

TEST_F(AddTest, WhoListensHearsTheAddition) {
    const auto entity{Registry.create()};
    EXPECT_TRUE(VE::Reflection::Add(Registry, entity, entt::resolve<Worker>()));
    EXPECT_EQ(Listener.Constructed, std::vector{entity});
}

TEST_F(AddTest, CanAddAComponentOnlyToAnEntityWithoutOne) {
    const auto entity{Registry.create()};
    EXPECT_TRUE(VE::Reflection::CanAdd(Registry, entity, entt::resolve<Worker>()));
    Registry.emplace<Worker>(entity);
    EXPECT_FALSE(VE::Reflection::CanAdd(Registry, entity, entt::resolve<Worker>()));
}

TEST_F(AddTest, DoesNotAddATypeThatWasNotRegistered) {
    const auto entity{Registry.create()};
    EXPECT_FALSE(VE::Reflection::CanAdd(Registry, entity, entt::resolve<NeverRegistered>()));
    EXPECT_FALSE(VE::Reflection::Add(Registry, entity, entt::resolve<NeverRegistered>()));
    EXPECT_FALSE(Registry.all_of<NeverRegistered>(entity));
}

namespace {

// A worker that is hired gets a badge too.
struct Badge {
    uint32_t Number{7};
};

// A machine hires nobody.
struct Machine {};

// A worker is hired rested and with a badge, and stays: no Remove. What is replaced is how tired it is, and the badge counts
// the replacements.
struct HiringOperations {
    static void Add(entt::registry& registry, const entt::entity entity) {
        registry.emplace<Worker>(entity, Worker{.Fatigue = 0.f});
        registry.emplace<Badge>(entity);
    }

    [[nodiscard]] static bool CanAdd(const entt::registry& registry, const entt::entity entity) {
        return !registry.any_of<Worker, Machine>(entity);
    }

    static void Replace(entt::registry& registry, const entt::entity entity, const Worker& worker) {
        registry.get<Worker>(entity).Fatigue = worker.Fatigue;
        ++registry.get<Badge>(entity).Number;
    }
};

class OwnOperationsTest : public testing::Test {
protected:
    OwnOperationsTest() { VE::Reflection::RegisterComponent<Worker, HiringOperations>(); }

    ~OwnOperationsTest() override { entt::meta_reset<Worker>(); }

    entt::registry Registry{};
};

}

TEST_F(OwnOperationsTest, AddsWithTheFunctionItWasRegisteredWith) {
    const auto entity{Registry.create()};
    EXPECT_TRUE(VE::Reflection::Add(Registry, entity, entt::resolve<Worker>()));
    EXPECT_TRUE((Registry.all_of<Worker, Badge>(entity)));
}

TEST_F(OwnOperationsTest, AsksTheFunctionItWasRegisteredWith) {
    const auto person{Registry.create()};
    const auto machine{Registry.create()};
    Registry.emplace<Machine>(machine);
    EXPECT_TRUE(VE::Reflection::CanAdd(Registry, person, entt::resolve<Worker>()));
    EXPECT_FALSE(VE::Reflection::CanAdd(Registry, machine, entt::resolve<Worker>()));
}

TEST_F(OwnOperationsTest, ReplacesWithTheFunctionItWasRegisteredWith) {
    const auto entity{Registry.create()};
    ASSERT_TRUE(VE::Reflection::Add(Registry, entity, entt::resolve<Worker>()));
    const entt::meta_any tired{Worker{.Fatigue = 0.8f}};
    EXPECT_TRUE(VE::Reflection::Replace(Registry, entity, tired));
    EXPECT_FLOAT_EQ(Registry.get<Worker>(entity).Fatigue, 0.8f);
    EXPECT_EQ(Registry.get<Badge>(entity).Number, 8u);
}

TEST_F(OwnOperationsTest, DoesNotRemoveAComponentWhoseOperationsHaveNoRemove) {
    const auto entity{Registry.create()};
    ASSERT_TRUE(VE::Reflection::Add(Registry, entity, entt::resolve<Worker>()));
    EXPECT_FALSE(VE::Reflection::Remove(Registry, entity, entt::resolve<Worker>()));
    EXPECT_TRUE(Registry.all_of<Worker>(entity));
}

// ---------------------------------------------------------------------------------------------------------------------
// Lesson 3.4: the compiler fills the descriptions, from the types and their annotations
// ---------------------------------------------------------------------------------------------------------------------

namespace {

// Nothing annotated: everything comes from the names.
struct TowerCrane {
    float ArmLength{40.f};
    Shift Turn{Shift::Night};

private:
    float _wear{};
};

class FilledByTheCompilerTest : public testing::Test {
protected:
    FilledByTheCompilerTest() { VE::Reflection::RegisterComponent<TowerCrane>(); }

    ~FilledByTheCompilerTest() override {
        entt::meta_reset<TowerCrane>();
        entt::meta_reset<Shift>();
    }
};

}

TEST_F(FilledByTheCompilerTest, NamesTheTypeAfterItself) {
    EXPECT_EQ(entt::resolve("TowerCrane"_hs), entt::resolve<TowerCrane>());
    const auto* const info{static_cast<const VE::Reflection::ComponentInfo*>(entt::resolve<TowerCrane>().custom())};
    ASSERT_NE(info, nullptr);
    EXPECT_STREQ(info->Label, "Tower Crane");
}

TEST_F(FilledByTheCompilerTest, RegistersThePublicFieldsInTheirOrder) {
    std::vector<std::string_view> names{};
    for (auto&& [_, field] : entt::resolve<TowerCrane>().data()) {
        names.push_back(field.name());
    }
    EXPECT_EQ(names, (std::vector<std::string_view>{"ArmLength", "Turn"}));
}

TEST_F(FilledByTheCompilerTest, RegistersTheEnumOfAFieldWithItsValues) {
    EXPECT_EQ(entt::resolve<Shift>().data("Day"_hs).get({}).cast<Shift>(), Shift::Day);
    EXPECT_EQ(entt::resolve<Shift>().data("Night"_hs).get({}).cast<Shift>(), Shift::Night);
}
