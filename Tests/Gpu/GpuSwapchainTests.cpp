#include "Platform/Gpu/GpuImage.h"
#include "Platform/Gpu/VulkanInstance.h"
#include "Support/GpuTest.h"

#include "Core/Log.h"
#include "Core/App/Window.h"
#include "Platform/Gpu/GpuCommands.h"
#include "Platform/Gpu/GpuDevice.h"
#include "Platform/Gpu/GpuSwapchain.h"

#include <GLFW/glfw3.h>
#include <entt/entt.hpp>

#include <array>
#include <memory>

namespace {

constexpr uint32_t FrameCount{6};

// A swapchain needs a window and a device that can present to it: the fixture makes its own. The base one says whether there is a GPU,
// and fails the test for what the validation layer says.
class GpuSwapchainTest : public GpuTest {
protected:
    void SetUp() override {
        GpuTest::SetUp();
        if (IsSkipped()) {
            return;
        }
        EngineWindow = std::make_unique<::Window>(Dispatcher, 900, 600, "Swapchain test");
        WindowDevice = std::make_unique<GpuDevice>(GpuPresentation::Window);
        Swapchain = std::make_unique<GpuSwapchain>(*WindowDevice, EngineWindow->GetGLFWWindow(), GpuVSync::Off);
        Log::Clear();
    }

    void TearDown() override {
        // Destroyed before the log is read: what the layer says while they go counts too.
        Swapchain.reset();
        WindowDevice.reset();
        EngineWindow.reset();
        GpuTest::TearDown();
    }

    // A frame of one color. False when the window gave no image to draw on.
    // waitsForGpu: something waits for the GPU after the image was drawn on, as a read of a buffer does.
    bool DrawFrame(const bool waitsForGpu = false) {
        WindowDevice->BeginFrame();
        const GpuImage* const image{Swapchain->GetImage()};
        if (image != nullptr) {
            auto& commands{WindowDevice->GetCommands()};
            const std::array<const GpuImage*, 1> colors{image};
            commands.SetRenderTarget(colors, nullptr);
            commands.ClearRenderTarget({.Color = glm::vec4{0.2f, 0.4f, 0.6f, 1.f}});
            if (waitsForGpu) {
                WindowDevice->FlushAndWait();
            }
        }
        Swapchain->Present();
        return image != nullptr;
    }

    void ResizeWindow(const int width, const int height) const {
        glfwSetWindowSize(EngineWindow->GetGLFWWindow(), width, height);
        glfwPollEvents();
    }

    entt::dispatcher Dispatcher{};
    std::unique_ptr<::Window> EngineWindow{};
    std::unique_ptr<GpuDevice> WindowDevice{};
    std::unique_ptr<GpuSwapchain> Swapchain{};
};

}

TEST_F(GpuSwapchainTest, FramesAreShownOneAfterTheOther) {
    for (uint32_t frame{0}; frame < FrameCount; ++frame) {
        EXPECT_TRUE(DrawFrame());
    }
    EXPECT_EQ(Swapchain->GetWidth(), 900u);
    EXPECT_EQ(Swapchain->GetHeight(), 600u);
}

TEST_F(GpuSwapchainTest, AWaitForTheGpuInTheMiddleOfAFrameKeepsTheWaitForTheImage) {
    for (uint32_t frame{0}; frame < FrameCount; ++frame) {
        EXPECT_TRUE(DrawFrame(true));
    }
}

TEST_F(GpuSwapchainTest, IsMadeAgainWhenTheWindowChangesSize) {
    EXPECT_TRUE(DrawFrame());
    ResizeWindow(1000, 700);
    // The frame that finds the old size may still be shown with it: the ones after are of the new size.
    for (uint32_t frame{0}; frame < FrameCount; ++frame) {
        DrawFrame();
    }
    EXPECT_EQ(Swapchain->GetWidth(), 1000u);
    EXPECT_EQ(Swapchain->GetHeight(), 700u);
    ResizeWindow(800, 500);
    for (uint32_t frame{0}; frame < FrameCount; ++frame) {
        DrawFrame();
    }
    EXPECT_EQ(Swapchain->GetWidth(), 800u);
    EXPECT_EQ(Swapchain->GetHeight(), 500u);
}

TEST_F(GpuSwapchainTest, IsMadeAgainWhenVSyncChanges) {
    EXPECT_TRUE(DrawFrame());
    Swapchain->SetVSync(GpuVSync::On);
    for (uint32_t frame{0}; frame < FrameCount; ++frame) {
        EXPECT_TRUE(DrawFrame());
    }
    Swapchain->SetVSync(GpuVSync::Off);
    for (uint32_t frame{0}; frame < FrameCount; ++frame) {
        EXPECT_TRUE(DrawFrame());
    }
}

TEST_F(GpuSwapchainTest, AFrameWithoutAnImageStillEnds) {
    // A frame that never asks for the image, as when nothing is drawn: the serials and the frames in flight go on.
    for (uint32_t frame{0}; frame < FrameCount; ++frame) {
        WindowDevice->BeginFrame();
        Swapchain->Present();
    }
    EXPECT_TRUE(DrawFrame());
}
