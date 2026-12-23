// What the engine registers, for the inspector and for the scene files. See Docs/Serialization.md.

#include "Components/Name.h"
#include "Components/Relationship.h"
#include "Components/Transforms/RelativeTransform.h"
#include "Components/Transforms/TransformDirtyFlag.h"
#include "Components/Transforms/WorldTransform.h"
#include "Coordinates/Transform.h"
#include "Core/TransformUtils.h"
#include "Core/Reflection/EngineReflection.h"
#include "Core/Reflection/Reflection.h"

#include <entt/entt.hpp>
#include <gtest/gtest.h>

#include <string_view>
#include <vector>

namespace {

class EngineReflectionTest : public testing::Test {
protected:
    EngineReflectionTest() { VE::Reflection::RegisterEngineComponents(); }

    ~EngineReflectionTest() override { entt::meta_reset(); }

    [[nodiscard]] static std::vector<std::string_view> FieldsOf(const entt::meta_type type) {
        std::vector<std::string_view> names{};
        for (auto&& [_, field] : type.data()) {
            names.push_back(field.name());
        }
        return names;
    }
};

}

TEST_F(EngineReflectionTest, RegistersTheNameHiddenInTheInspector) {
    const entt::meta_type name{entt::resolve<Name>()};
    EXPECT_EQ(FieldsOf(name), (std::vector<std::string_view>{"Value"}));
    const auto* const info{static_cast<const VE::Reflection::ComponentInfo*>(name.custom())};
    ASSERT_NE(info, nullptr);
    EXPECT_TRUE(info->IsHiddenInInspector);
}

TEST_F(EngineReflectionTest, DescribesTheTransformByItsFields) {
    EXPECT_EQ(FieldsOf(entt::resolve<Transform>()), (std::vector<std::string_view>{"Position", "Rotation", "Scale"}));
    EXPECT_EQ(FieldsOf(entt::resolve<RelativeTransform>()), (std::vector<std::string_view>{"Value"}));
    EXPECT_EQ(entt::resolve<RelativeTransform>().data(entt::hashed_string::value("Value")).type(), entt::resolve<Transform>());
}

TEST_F(EngineReflectionTest, AddsATransformWithItsPlaceInTheHierarchy) {
    entt::registry registry{};
    const auto entity{registry.create()};
    ASSERT_TRUE(VE::Reflection::CanAdd(registry, entity, entt::resolve<RelativeTransform>()));
    EXPECT_TRUE(VE::Reflection::Add(registry, entity, entt::resolve<RelativeTransform>()));
    EXPECT_TRUE((registry.all_of<RelativeTransform, WorldTransform, Relationship, TransformDirtyFlag>(entity)));
    EXPECT_FALSE(VE::Reflection::CanAdd(registry, entity, entt::resolve<RelativeTransform>()));
}

TEST_F(EngineReflectionTest, ReplacesATransformAndMarksItToCompute) {
    entt::registry registry{};
    const auto entity{registry.create()};
    TransformUtils::AddTransform(registry, entity);
    registry.clear<TransformDirtyFlag>();
    const entt::meta_any moved{RelativeTransform{Transform{glm::vec3{1.f, 2.f, 3.f}}}};
    EXPECT_TRUE(VE::Reflection::Replace(registry, entity, moved));
    EXPECT_EQ(registry.get<RelativeTransform>(entity).Value.Position, (glm::vec3{1.f, 2.f, 3.f}));
    EXPECT_TRUE(registry.all_of<TransformDirtyFlag>(entity)) << "the TransformSystem computes only the marked ones";
}

TEST_F(EngineReflectionTest, DoesNotRemoveATransform) {
    entt::registry registry{};
    const auto entity{registry.create()};
    TransformUtils::AddTransform(registry, entity);
    EXPECT_FALSE(VE::Reflection::Remove(registry, entity, entt::resolve<RelativeTransform>()));
    EXPECT_TRUE(registry.all_of<RelativeTransform>(entity));
}

TEST_F(EngineReflectionTest, TheChildrenOfAnEntityCanOnlyBeRead) {
    entt::registry registry{};
    const auto parent{registry.create()};
    const auto child{registry.create()};
    TransformUtils::AddTransform(registry, parent);
    TransformUtils::AddTransform(registry, child, Transform{}, parent);
    const entt::meta_data children{entt::resolve<Relationship>().data(entt::hashed_string::value("Children"))};
    ASSERT_TRUE(children);
    EXPECT_TRUE(children.is_const()) << "they are the other side of the parents, which is what is saved";
    entt::meta_any relationship{registry.get<Relationship>(parent)};
    EXPECT_EQ(children.get(relationship).cast<const std::vector<entt::entity>&>(), std::vector{child});
}

TEST_F(EngineReflectionTest, ReplacesTheParentOnBothSides) {
    entt::registry registry{};
    const auto parent{registry.create()};
    const auto child{registry.create()};
    TransformUtils::AddTransform(registry, child);
    EXPECT_TRUE(VE::Reflection::Replace(registry, child, entt::meta_any{Relationship{.Parent = parent}}));
    EXPECT_EQ(registry.get<Relationship>(child).Parent, parent);
    EXPECT_EQ(registry.get<Relationship>(parent).Children, std::vector{child});
}
