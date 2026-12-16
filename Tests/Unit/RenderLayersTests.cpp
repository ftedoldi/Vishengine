// The layers of the render targets, and their names in the model files.

#include "Components/RenderingComponents.h"

#include <gtest/gtest.h>

TEST(RenderLayersTest, AreFoundByTheNameOfTheirEnumerator) {
    EXPECT_EQ(FindRenderLayer("SceneMeshes"), RenderLayer::SceneMeshes);
    EXPECT_EQ(FindRenderLayer("ShadowCasters"), RenderLayer::ShadowCasters);
    EXPECT_EQ(FindRenderLayer("DebugFrustumIntersections"), RenderLayer::DebugFrustumIntersections);
    EXPECT_EQ(FindRenderLayer("DebugLines"), RenderLayer::DebugLines);
}

TEST(RenderLayersTest, ANameOfNoLayerIsNotFound) {
    EXPECT_FALSE(FindRenderLayer("").has_value());
    EXPECT_FALSE(FindRenderLayer("scenemeshes").has_value()) << "the case counts";
    EXPECT_FALSE(FindRenderLayer("Ground").has_value());
}
