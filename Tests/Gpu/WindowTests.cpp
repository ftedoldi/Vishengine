#include "Core/Log.h"
#include "Support/GlfwInput.h"
#include "Support/GpuTest.h"
#include "Support/LogTesting.h"

#include "Core/App/Window.h"
#include "Events/ApplicationEvents.h"
#include "Events/WindowEvents.h"

#include <entt/entt.hpp>
#include <gmock/gmock.h>

#include <memory>
#include <vector>

namespace {

// The base fixture is only used to check that there is a GPU and a display: Window manages GLFW on its own.
class WindowTest : public GpuTest {
protected:
    void SetUp() override {
        GpuTest::SetUp();
        if (IsSkipped()) {
            return;
        }
        Log::Clear();

        EngineWindow = std::make_unique<::Window>(Dispatcher, 900, 600, "Window test");
    }

    [[nodiscard]] GLFWwindow* Handle() const { return EngineWindow->GetGLFWWindow(); }

    template<typename Event>
    struct Recorder {
        explicit Recorder(entt::dispatcher& dispatcher) { dispatcher.sink<Event>().template connect<&Recorder::OnEvent>(this); }
        void OnEvent(const Event& event) { Events.push_back(event); }
        std::vector<Event> Events{};
    };

    entt::dispatcher Dispatcher{};
    std::unique_ptr<::Window> EngineWindow{};
};

}

TEST_F(WindowTest, HasTheRequestedSize) {
    EXPECT_EQ(EngineWindow->GetWidth(), 900);
    EXPECT_EQ(EngineWindow->GetHeight(), 600);
    EXPECT_FALSE(EngineWindow->ShouldWindowClose());
    EXPECT_FALSE(EngineWindow->IsMinimized());
}

TEST_F(WindowTest, HasNoGraphicsApiOfItsOwn) {
    EXPECT_EQ(glfwGetWindowAttrib(Handle(), GLFW_CLIENT_API), GLFW_NO_API) << "Vulkan makes the surface of the window";
}

TEST_F(WindowTest, MouseButtonEventsAreDispatched) {
    const Recorder<WindowsEvents::MousePressedEvent> recorder{Dispatcher};
    GlfwInput::PressMouse(Handle(), GLFW_MOUSE_BUTTON_LEFT);
    GlfwInput::ReleaseMouse(Handle(), GLFW_MOUSE_BUTTON_LEFT);
    EXPECT_TRUE(recorder.Events.empty()) << "not in the middle of glfwPollEvents()";
    Dispatcher.update();
    ASSERT_EQ(recorder.Events.size(), 2u);
    EXPECT_EQ(recorder.Events[0].Button, GLFW_MOUSE_BUTTON_LEFT);
    EXPECT_EQ(recorder.Events[0].Action, GLFW_PRESS);
    EXPECT_EQ(recorder.Events[1].Action, GLFW_RELEASE);
}

TEST_F(WindowTest, WheelEventsAreDispatched) {
    const Recorder<WindowsEvents::MouseScrolledEvent> recorder{Dispatcher};
    GlfwInput::Scroll(Handle(), 2.5);
    GlfwInput::Scroll(Handle(), -1.0);
    EXPECT_TRUE(recorder.Events.empty()) << "not in the middle of glfwPollEvents()";
    Dispatcher.update();
    ASSERT_EQ(recorder.Events.size(), 2u);
    EXPECT_FLOAT_EQ(recorder.Events[0].YOffset, 2.5f);
    EXPECT_FLOAT_EQ(recorder.Events[1].YOffset, -1.f);
}

TEST_F(WindowTest, FollowsTheSizeOfTheFramebuffer) {
    _glfwInputFramebufferSize(Handle(), 1024, 768);
    EXPECT_EQ(EngineWindow->GetWidth(), 1024);
    EXPECT_EQ(EngineWindow->GetHeight(), 768);
}

TEST_F(WindowTest, AnEmptyFramebufferCountsAsMinimized) {
    _glfwInputFramebufferSize(Handle(), 0, 0);
    EXPECT_TRUE(EngineWindow->IsMinimized());
    _glfwInputFramebufferSize(Handle(), 900, 600);
    EXPECT_FALSE(EngineWindow->IsMinimized());
}

TEST_F(WindowTest, MinimizingAndRestoring) {
    glfwIconifyWindow(Handle());
    glfwPollEvents();
    EXPECT_TRUE(EngineWindow->IsMinimized());
    glfwRestoreWindow(Handle());
    glfwPollEvents();
    EXPECT_FALSE(EngineWindow->IsMinimized());
}

TEST_F(WindowTest, TheExitRequestClosesTheWindow) {
    Dispatcher.enqueue<ApplicationEvents::ExitRequestedEvent>();
    Dispatcher.update();
    EXPECT_TRUE(EngineWindow->ShouldWindowClose());
}

TEST_F(WindowTest, RefreshCallbackIsCalledWhenTheContentMustBeRedrawn) {
    int calls{0};
    EngineWindow->SetRefreshCallback([&calls] { ++calls; });
    _glfwInputWindowDamage(Handle());
    EXPECT_EQ(calls, 1);
    EngineWindow->SetRefreshCallback({});
    _glfwInputWindowDamage(Handle());
    EXPECT_EQ(calls, 1);
}

TEST_F(WindowTest, StopsListeningToTheDispatcherWhenDestroyed) {
    EngineWindow.reset();
    Dispatcher.enqueue<ApplicationEvents::ExitRequestedEvent>();
    EXPECT_NO_FATAL_FAILURE(Dispatcher.update());
}

TEST_F(WindowTest, TheDefaultSizeFitsTheEditor) {
    EngineWindow.reset();
    EngineWindow = std::make_unique<::Window>(Dispatcher);
    EXPECT_GE(EngineWindow->GetWidth(), 960);
    EXPECT_GE(EngineWindow->GetHeight(), 600);
}
