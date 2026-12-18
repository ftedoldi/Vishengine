#include "OpenGLTest.h"

#include <cstdlib>
#include <string_view>

namespace {

void GLAPIENTRY CollectErrors(GLenum, const GLenum type, GLuint, GLenum, GLsizei, const GLchar* const message, const void* const userParameter) {
    if (type == GL_DEBUG_TYPE_ERROR) {
        static_cast<std::vector<std::string>*>(const_cast<void*>(userParameter))->emplace_back(message);
    }
}

bool IsOpenGLRequired() {
    const char* const value{std::getenv("VISHENGINE_REQUIRE_OPENGL")};
    return value != nullptr && std::string_view{value} == "1";
}

}

void PrintTo(const Pixel& pixel, std::ostream* const os) {
    *os << "rgba(" << +pixel.R << ", " << +pixel.G << ", " << +pixel.B << ", " << +pixel.A << ")";
}

#pragma region Queries

const Pixel& PixelImage::At(const int x, const int y) const {
    return Pixels.at(static_cast<std::size_t>(y) * Width + x);
}

const Pixel& PixelImage::Center() const {
    return At(Width / 2, Height / 2);
}

#pragma endregion

OpenGLTest::OpenGLTest() {
    if (!glfwInit()) {
        return;
    }
    glfwDefaultWindowHints();
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 6);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_OPENGL_DEBUG_CONTEXT, GLFW_TRUE);
    glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
    Window = glfwCreateWindow(320, 240, "Vishengine tests", nullptr, nullptr);
    glfwDefaultWindowHints();
    if (!Window) {
        return;
    }
    glfwMakeContextCurrent(Window);
    if (gladLoadGL(glfwGetProcAddress) == 0) {
        glfwDestroyWindow(Window);
        Window = nullptr;
        return;
    }

    glEnable(GL_DEBUG_OUTPUT);
    glEnable(GL_DEBUG_OUTPUT_SYNCHRONOUS);
    glDebugMessageCallback(CollectErrors, &_errors);

    // Same state as the constructor of Window.
    glEnable(GL_DEPTH_TEST);
    glClipControl(GL_LOWER_LEFT, GL_ZERO_TO_ONE);
    glEnable(GL_CULL_FACE);
}

OpenGLTest::~OpenGLTest() {
    if (Window) {
        for (const auto& error : _errors) {
            ADD_FAILURE() << "OpenGL error: " << error;
        }
        glDebugMessageCallback(nullptr, nullptr);
    }
    glfwTerminate();
}

#pragma region Setup

void OpenGLTest::SetUp() {
    if (!Window) {
        if (IsOpenGLRequired()) {
            FAIL() << "An OpenGL 4.6 context could not be created";
        }
        GTEST_SKIP() << "An OpenGL 4.6 context could not be created";
    }
}

void OpenGLTest::TearDown() {
    if (Window) {
        // Errors not reported through the debug callback.
        EXPECT_EQ(glGetError(), static_cast<GLenum>(GL_NO_ERROR));
    }
}

#pragma endregion

bool OpenGLTest::HasOpenGL() const {
    return Window != nullptr;
}

#pragma region Textures

PixelImage OpenGLTest::ReadTexture(const uint32_t textureID) {
    PixelImage image{};
    image.Width = TextureParameter(textureID, GL_TEXTURE_WIDTH);
    image.Height = TextureParameter(textureID, GL_TEXTURE_HEIGHT);
    image.Pixels.resize(static_cast<std::size_t>(image.Width) * image.Height);
    if (!image.Pixels.empty()) {
        glGetTextureImage(textureID, 0, GL_RGBA, GL_UNSIGNED_BYTE, static_cast<GLsizei>(image.Pixels.size() * sizeof(Pixel)), image.Pixels.data());
    }
    return image;
}

int OpenGLTest::TextureParameter(const uint32_t textureID, const GLenum parameter) {
    GLint value{};
    glGetTextureLevelParameteriv(textureID, 0, parameter, &value);
    return value;
}

uint32_t OpenGLTest::TextureID(const Texture& texture) {
    constexpr unsigned unit{15};
    GLint textureID{};
    texture.BindTexture(unit);
    glActiveTexture(GL_TEXTURE0 + unit);
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &textureID);
    glActiveTexture(GL_TEXTURE0);
    glBindTextureUnit(unit, 0);
    return static_cast<uint32_t>(textureID);
}

#pragma endregion
