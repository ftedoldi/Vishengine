// The layers of the views, and their names in the model files.

#include "Components/RenderingComponents.h"

#include <gtest/gtest.h>

TEST(RenderLayersTest, AreFoundByTheNameOfTheirEnumerator) {
    EXPECT_EQ(FindRenderLayer("SceneMeshes"), RenderLayer::SceneMeshes);
    EXPECT_EQ(FindRenderLayer("ShadowCasters"), RenderLayer::ShadowCasters);
    EXPECT_EQ(FindRenderLayer("Culling"), RenderLayer::Culling);
    EXPECT_EQ(FindRenderLayer("DebugLines"), RenderLayer::DebugLines);
}

TEST(RenderLayersTest, TheNameThatALayerHadBeforeIsStillFound) {
    EXPECT_EQ(FindRenderLayer("DebugFrustumIntersections"), RenderLayer::Culling);
}

TEST(RenderLayersTest, ANameOfNoLayerIsNotFound) {
    EXPECT_FALSE(FindRenderLayer("").has_value());
    EXPECT_FALSE(FindRenderLayer("scenemeshes").has_value()) << "the case counts";
    EXPECT_FALSE(FindRenderLayer("Ground").has_value());
}
