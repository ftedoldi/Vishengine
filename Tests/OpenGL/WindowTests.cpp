#include "Support/GlfwInput.h"
#include "Support/LogTesting.h"
#include "Support/OpenGLTest.h"

#include "Core/Window.h"
#include "Events/ApplicationEvents.h"
#include "Events/WindowEvents.h"

#include <entt/entt.hpp>
#include <gmock/gmock.h>

#include <memory>
#include <vector>

namespace {

// The base fixture is only used to check that OpenGL is available: Window manages GLFW and its context on its own.
class WindowTest : public OpenGLTest {
protected:
    void SetUp() override {
        OpenGLTest::SetUp();
        if (!HasOpenGL()) {
            return;
        }
        glfwDestroyWindow(OpenGLTest::Window);
        OpenGLTest::Window = nullptr;
        Log::Clear();

        EngineWindow = std::make_unique<::Window>(Dispatcher);
        EngineWindow->Initialize(900, 600, "Window test");
    }

    GLFWwindow* Handle() const { return EngineWindow->GetGLFWWindow(); }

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

TEST_F(WindowTest, CreatesAnOpenGL46CoreContext) {
    EXPECT_EQ(glfwGetCurrentContext(), Handle());
    GLint major{}, minor{}, profile{};
    glGetIntegerv(GL_MAJOR_VERSION, &major);
    glGetIntegerv(GL_MINOR_VERSION, &minor);
    glGetIntegerv(GL_CONTEXT_PROFILE_MASK, &profile);
    EXPECT_EQ(major * 10 + minor, 46);
    EXPECT_NE(profile & GL_CONTEXT_CORE_PROFILE_BIT, 0);
    EXPECT_TRUE(LogTesting::HasMessage(LogLevel::Info, "OpenGL 4.6"));
}

TEST_F(WindowTest, SetsUpTheOpenGLState) {
    EXPECT_EQ(glIsEnabled(GL_DEPTH_TEST), GL_TRUE);
    EXPECT_EQ(glIsEnabled(GL_CULL_FACE), GL_TRUE);
    EXPECT_EQ(glIsEnabled(GL_DEBUG_OUTPUT), GL_TRUE);
}

TEST_F(WindowTest, OpenGLErrorsAreLogged) {
    glDebugMessageInsert(GL_DEBUG_SOURCE_APPLICATION, GL_DEBUG_TYPE_ERROR, 1, GL_DEBUG_SEVERITY_HIGH, -1, "test error");
    glDebugMessageInsert(GL_DEBUG_SOURCE_APPLICATION, GL_DEBUG_TYPE_PERFORMANCE, 2, GL_DEBUG_SEVERITY_MEDIUM, -1, "test warning");
    glDebugMessageInsert(GL_DEBUG_SOURCE_APPLICATION, GL_DEBUG_TYPE_OTHER, 4, GL_DEBUG_SEVERITY_NOTIFICATION, -1, "test notification");
    EXPECT_TRUE(LogTesting::HasMessage(LogLevel::Error, "OpenGL Application error (1): test error"));
    EXPECT_TRUE(LogTesting::HasMessage(LogLevel::Warning, "OpenGL Application performance (2): test warning"));
    EXPECT_FALSE(LogTesting::HasMessage(LogLevel::Info, "test notification")) << "notifications are too verbose";
}

TEST_F(WindowTest, KeyEventsAreDispatched) {
    const Recorder<WindowsEvents::KeyPressedEvent> recorder{Dispatcher};
    _glfwInputKey(Handle(), GLFW_KEY_A, 30, GLFW_PRESS, GLFW_MOD_SHIFT);
    EXPECT_TRUE(recorder.Events.empty()) << "not in the middle of glfwPollEvents()";
    Dispatcher.update();
    ASSERT_EQ(recorder.Events.size(), 1u);
    EXPECT_EQ(recorder.Events[0].Key, GLFW_KEY_A);
    EXPECT_EQ(recorder.Events[0].Scancode, 30);
    EXPECT_EQ(recorder.Events[0].Action, GLFW_PRESS);
    EXPECT_EQ(recorder.Events[0].Mods, GLFW_MOD_SHIFT);
}

TEST_F(WindowTest, MouseButtonEventsAreDispatched) {
    const Recorder<WindowsEvents::MousePressedEvent> recorder{Dispatcher};
    GlfwInput::PressMouse(Handle(), GLFW_MOUSE_BUTTON_LEFT);
    GlfwInput::ReleaseMouse(Handle(), GLFW_MOUSE_BUTTON_LEFT);
    Dispatcher.update();
    ASSERT_EQ(recorder.Events.size(), 2u);
    EXPECT_EQ(recorder.Events[0].Button, GLFW_MOUSE_BUTTON_LEFT);
    EXPECT_EQ(recorder.Events[0].Action, GLFW_PRESS);
    EXPECT_EQ(recorder.Events[1].Action, GLFW_RELEASE);
}

TEST_F(WindowTest, MouseMovementsAreDispatched) {
    const Recorder<WindowsEvents::MouseMovedEvent> recorder{Dispatcher};
    _glfwInputCursorPos(Handle(), 123.0, 45.0);
    Dispatcher.update();
    ASSERT_FALSE(recorder.Events.empty());
    EXPECT_EQ(recorder.Events.back().XMousePosition, 123.0);
    EXPECT_EQ(recorder.Events.back().YMousePosition, 45.0);
}

TEST_F(WindowTest, FramebufferResizesAreDispatched) {
    const Recorder<WindowsEvents::FrameBufferSizeChangedEvent> recorder{Dispatcher};
    _glfwInputFramebufferSize(Handle(), 1024, 768);
    Dispatcher.update();
    EXPECT_EQ(EngineWindow->GetWidth(), 1024);
    EXPECT_EQ(EngineWindow->GetHeight(), 768);
    ASSERT_FALSE(recorder.Events.empty());
    EXPECT_FLOAT_EQ(recorder.Events.back().Width, 1024.f);
    EXPECT_FLOAT_EQ(recorder.Events.back().Height, 768.f);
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

TEST_F(WindowTest, SwapsBuffers) {
    glClear(GL_COLOR_BUFFER_BIT);
    EXPECT_NO_FATAL_FAILURE(EngineWindow->Update());
    EXPECT_EQ(glfwGetError(nullptr), GLFW_NO_ERROR);
}

TEST_F(WindowTest, StopsListeningToTheDispatcherWhenDestroyed) {
    EngineWindow.reset();
    Dispatcher.enqueue<ApplicationEvents::ExitRequestedEvent>();
    EXPECT_NO_FATAL_FAILURE(Dispatcher.update());
}

TEST_F(WindowTest, TheDefaultSizeFitsTheEditor) {
    EngineWindow.reset();
    EngineWindow = std::make_unique<::Window>(Dispatcher);
    EngineWindow->Initialize();
    EXPECT_GE(EngineWindow->GetWidth(), 960);
    EXPECT_GE(EngineWindow->GetHeight(), 600);
}

TEST_F(WindowTest, CanBeDestroyedWithoutBeingInitialized) {
    EngineWindow.reset();
    EXPECT_NO_FATAL_FAILURE((::Window{Dispatcher}));
}
