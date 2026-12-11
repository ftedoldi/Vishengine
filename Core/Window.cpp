#include "Window.h"

#include "Core/Log.h"

#include <glad/gl.h>

#include <GLFW/glfw3.h>

#include <algorithm>
#include <stdexcept>

namespace {

const char* DebugSourceName(const GLenum source) {
    switch (source) {
        case GL_DEBUG_SOURCE_API:             return "API";
        case GL_DEBUG_SOURCE_WINDOW_SYSTEM:   return "Window system";
        case GL_DEBUG_SOURCE_SHADER_COMPILER: return "Shader compiler";
        case GL_DEBUG_SOURCE_THIRD_PARTY:     return "Third party";
        case GL_DEBUG_SOURCE_APPLICATION:     return "Application";
        default:                              return "Other";
    }
}

const char* DebugTypeName(const GLenum type) {
    switch (type) {
        case GL_DEBUG_TYPE_ERROR:               return "error";
        case GL_DEBUG_TYPE_DEPRECATED_BEHAVIOR: return "deprecated behavior";
        case GL_DEBUG_TYPE_UNDEFINED_BEHAVIOR:  return "undefined behavior";
        case GL_DEBUG_TYPE_PORTABILITY:         return "portability";
        case GL_DEBUG_TYPE_PERFORMANCE:         return "performance";
        case GL_DEBUG_TYPE_MARKER:              return "marker";
        default:                                return "other";
    }
}

void GLAPIENTRY MessageCallback(const GLenum source, const GLenum type, const GLuint id, const GLenum severity,
                                const GLsizei, const GLchar* const message, const void* const) {
    const auto text{std::format("OpenGL {} {} ({}): {}", DebugSourceName(source), DebugTypeName(type), id, message)};
    if (type == GL_DEBUG_TYPE_ERROR || severity == GL_DEBUG_SEVERITY_HIGH) {
        Log::Write(LogLevel::Error, text);
    } else if (severity == GL_DEBUG_SEVERITY_MEDIUM) {
        Log::Write(LogLevel::Warning, text);
    } else {
        Log::Write(LogLevel::Info, text);
    }
}

}

Window::Window(entt::dispatcher& eventDispatcher, int width, int height, const std::string& windowName) : _eventDispatcher{eventDispatcher} {
    if (!glfwInit()) {
        throw std::runtime_error("Failed to initialize GLFW");
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 6);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    // Created hidden, shown once positioned to avoid a visible jump.
    glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);

    // Default size: 80% of the primary monitor's work area (the editor needs room for its panels).
    int workAreaX{0};
    int workAreaY{0};
    int workAreaWidth{1600};
    int workAreaHeight{900};
    if (GLFWmonitor* const monitor{glfwGetPrimaryMonitor()}) {
        glfwGetMonitorWorkarea(monitor, &workAreaX, &workAreaY, &workAreaWidth, &workAreaHeight);
    }
    if (width <= 0 || height <= 0) {
        width = std::max(960, workAreaWidth * 4 / 5);
        height = std::max(600, workAreaHeight * 4 / 5);
    }

    _width = width;
    _height = height;

    _window = glfwCreateWindow(width, height, windowName.c_str(), nullptr, nullptr);
    if (!_window){
        glfwTerminate();
        throw std::runtime_error("Failed to create GLFW window");
    }

    glfwSetWindowPos(_window, workAreaX + (workAreaWidth - width) / 2, workAreaY + (workAreaHeight - height) / 2);
    glfwSetWindowSizeLimits(_window, 800, 500, GLFW_DONT_CARE, GLFW_DONT_CARE);
    glfwShowWindow(_window);

    glfwMakeContextCurrent(_window);

    if (const int version{gladLoadGL(glfwGetProcAddress)}; version == 0){
        glfwDestroyWindow(_window);
        _window = nullptr;
        glfwTerminate();
        throw std::runtime_error("Failed to initialize GLAD");
    }

    // Present at the display refresh rate instead of spinning the GPU at hundreds of frames per second.
    glfwSwapInterval(1);

    glEnable(GL_DEBUG_OUTPUT);
    // Report messages on the calling thread, right after the call that caused them.
    glEnable(GL_DEBUG_OUTPUT_SYNCHRONOUS);
    glDebugMessageCallback(MessageCallback, nullptr);
    glDebugMessageControl(GL_DONT_CARE, GL_DONT_CARE, GL_DEBUG_SEVERITY_NOTIFICATION, 0, nullptr, GL_FALSE);
    glEnable(GL_DEPTH_TEST);
    // Clip space depth from 0 to 1 as in Vulkan, as the matrices of GLM_FORCE_DEPTH_ZERO_TO_ONE make it. See Docs/Vulkan.md.
    glClipControl(GL_LOWER_LEFT, GL_ZERO_TO_ONE);
    // Cull faces with vertices in a clockwise order by default
    glEnable(GL_CULL_FACE);

    // Sets the windowComponent user pointer to this so that in the glfw callbacks the pointer to this can be taken
    glfwSetWindowUserPointer(_window, this);

    glfwSetInputMode(_window, GLFW_CURSOR, GLFW_CURSOR_NORMAL);

    _setFramebufferSizeCallback();
    _setMouseButtonCallback();
    _setScrollCallback();

    glfwSetWindowRefreshCallback(_window, [](GLFWwindow* window) {
        if (auto* const selfWindow{static_cast<Window*>(glfwGetWindowUserPointer(window))}; selfWindow && selfWindow->_refreshCallback) {
            selfWindow->_refreshCallback();
        }
    });

    Log::Info("OpenGL {} on {}", reinterpret_cast<const char*>(glGetString(GL_VERSION)),
              reinterpret_cast<const char*>(glGetString(GL_RENDERER)));

    // Last, when nothing can throw anymore: the destructor, which disconnects it, does not run for a constructor that throws.
    _eventDispatcher.sink<ApplicationEvents::ExitRequestedEvent>().connect<&Window::_onExitRequested>(this);
}

Window::~Window() {
    _eventDispatcher.sink<ApplicationEvents::ExitRequestedEvent>().disconnect(this);
    glfwDestroyWindow(_window);
    glfwTerminate();
}

#pragma region Queries

bool Window::ShouldWindowClose() const {
    return glfwWindowShouldClose(_window);
}

bool Window::IsMinimized() const {
    return glfwGetWindowAttrib(_window, GLFW_ICONIFIED) == GLFW_TRUE || _width <= 0 || _height <= 0;
}

#pragma endregion

void Window::Update() const {
    glfwSwapBuffers(_window);
}

#pragma region Setters

void Window::SetVSync(const bool isOn) {
    if (isOn != _isVSyncOn) {
        glfwSwapInterval(isOn ? 1 : 0);
        _isVSyncOn = isOn;
    }
}

void Window::SetWidth(const int32_t width) {
    _width = width;
}

void Window::SetHeight(const int32_t height) {
    _height = height;
}

void Window::SetRefreshCallback(std::move_only_function<void()> refreshCallback) {
    _refreshCallback = std::move(refreshCallback);
}

#pragma endregion

#pragma region Getters

int32_t Window::GetWidth() const {
    return _width;
}

int32_t Window::GetHeight() const {
    return _height;
}

GLFWwindow* Window::GetGLFWWindow() const {
    return _window;
}

#pragma endregion

void Window::_setFramebufferSizeCallback() const {
    const auto framebufferSizeCallback{[](GLFWwindow* window, const int width, const int height) {
        if (auto* const selfWindow{static_cast<Window*>(glfwGetWindowUserPointer(window))}) {
            selfWindow->SetWidth(width);
            selfWindow->SetHeight(height);
        }
    }};

    glfwSetFramebufferSizeCallback(_window, framebufferSizeCallback);
}

void Window::_setMouseButtonCallback() const {
    const auto mouseButtonCallback{[](GLFWwindow* window, const int button, const int action, int) {
        if (const auto* const selfWindow{static_cast<Window*>(glfwGetWindowUserPointer(window))}) {
            double xPosition{};
            double yPosition{};
            glfwGetCursorPos(window, &xPosition, &yPosition);
            selfWindow->_eventDispatcher.enqueue(WindowsEvents::MousePressedEvent{button, action, static_cast<float>(xPosition), static_cast<float>(yPosition)});
        }
    }};

    glfwSetMouseButtonCallback(_window, mouseButtonCallback);
}

void Window::_setScrollCallback() const {
    glfwSetScrollCallback(_window, [](GLFWwindow* const window, double, const double yOffset) {
        if (const auto* const selfWindow{static_cast<Window*>(glfwGetWindowUserPointer(window))}) {
            selfWindow->_eventDispatcher.enqueue(WindowsEvents::MouseScrolledEvent{static_cast<float>(yOffset)});
        }
    });
}

void Window::_onExitRequested(ApplicationEvents::ExitRequestedEvent) const {
    glfwSetWindowShouldClose(_window, GLFW_TRUE);
}
