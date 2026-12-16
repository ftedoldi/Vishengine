// What the engine registers, for the inspector and for the scene files. See Docs/Serialization.md.

#include "Components/Name.h"
#include "Coordinates/Transform.h"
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
}
