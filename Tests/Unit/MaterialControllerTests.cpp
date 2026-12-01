#include "Support/GlmTesting.h"

#include "Controllers/MaterialController.h"

#include <gtest/gtest.h>

namespace {

MaterialData MakeMaterial(const glm::vec4 diffuse) {
    MaterialData material{};
    material.ColorDiffuse = diffuse;
    return material;
}

}

TEST(MaterialController, StoresOneMaterialPerMesh) {
    MaterialController controller{};
    controller.AddMaterial(1, MakeMaterial({1.f, 0.f, 0.f, 1.f}));
    controller.AddMaterial(2, MakeMaterial({0.f, 1.f, 0.f, 1.f}));
    EXPECT_EQ(controller.GetMaterialData(1).ColorDiffuse, glm::vec4(1.f, 0.f, 0.f, 1.f));
    EXPECT_EQ(controller.GetMaterialData(2).ColorDiffuse, glm::vec4(0.f, 1.f, 0.f, 1.f));
}

TEST(MaterialController, AddingTwiceKeepsTheFirstMaterial) {
    MaterialController controller{};
    controller.AddMaterial(1, MakeMaterial({1.f, 0.f, 0.f, 1.f}));
    controller.AddMaterial(1, MakeMaterial({0.f, 1.f, 0.f, 1.f}));
    EXPECT_EQ(controller.GetMaterialData(1).ColorDiffuse, glm::vec4(1.f, 0.f, 0.f, 1.f));
}

TEST(MaterialController, UpdateReplacesTheMaterial) {
    MaterialController controller{};
    controller.AddMaterial(1, MakeMaterial({1.f, 0.f, 0.f, 1.f}));
    controller.UpdateMaterialData(1, MakeMaterial({0.f, 1.f, 0.f, 1.f}));
    EXPECT_EQ(controller.GetMaterialData(1).ColorDiffuse, glm::vec4(0.f, 1.f, 0.f, 1.f));
}

TEST(MaterialController, UpdateAddsAMissingMaterial) {
    MaterialController controller{};
    controller.UpdateMaterialData(7, MakeMaterial({0.f, 0.f, 1.f, 1.f}));
    EXPECT_EQ(controller.GetMaterialData(7).ColorDiffuse, glm::vec4(0.f, 0.f, 1.f, 1.f));
}

TEST(MaterialController, TheRevisionChangesWithTheMaterials) {
    MaterialController controller{};
    const auto initial{controller.GetRevision()};
    controller.AddMaterial(1, MakeMaterial(glm::vec4{1.f}));
    const auto afterAdd{controller.GetRevision()};
    controller.UpdateMaterialData(1, MakeMaterial(glm::vec4{0.f}));
    EXPECT_NE(afterAdd, initial);
    EXPECT_NE(controller.GetRevision(), afterAdd);
}

TEST(MaterialController, KeepsTheTextures) {
    MaterialController controller{};
    auto material{MakeMaterial(glm::vec4{1.f})};
    const auto texture{std::make_shared<Texture>()};
    material.TexturesDiffuse.push_back(texture);
    controller.AddMaterial(1, std::move(material));
    ASSERT_EQ(controller.GetMaterialData(1).TexturesDiffuse.size(), 1u);
    EXPECT_EQ(controller.GetMaterialData(1).TexturesDiffuse.front(), texture);
    EXPECT_TRUE(controller.GetMaterialData(1).TexturesSpecular.empty());
}
