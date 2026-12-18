#pragma once

#include "AssetStores/Texture.h"

#include <glad/gl.h>

#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <gtest/gtest.h>

#include <cstdint>
#include <string>
#include <vector>

struct Pixel {
    uint8_t R{};
    uint8_t G{};
    uint8_t B{};
    uint8_t A{};

    bool operator==(const Pixel&) const = default;
};

void PrintTo(const Pixel& pixel, std::ostream* os);

// An image read back from the GPU. Row 0 is the bottom one, as in OpenGL.
struct PixelImage {
    int Width{};
    int Height{};
    std::vector<Pixel> Pixels{};

#pragma region Queries

    [[nodiscard]] const Pixel& At(int x, int y) const;

    [[nodiscard]] const Pixel& Center() const;

    template<typename Predicate>
    [[nodiscard]] int Count(Predicate predicate) const;

#pragma endregion
};

template<typename Predicate>
int PixelImage::Count(Predicate predicate) const {
    int count{0};
    for (const auto& pixel : Pixels) {
        count += predicate(pixel) ? 1 : 0;
    }
    return count;
}

// Gives every test a fresh OpenGL 4.6 context (of a hidden window), set up like the one of the engine.
// Any OpenGL error reported during the test makes it fail.
// The context is created by the constructor and destroyed by the destructor, so it outlives the members of the derived
// fixtures. Derived fixtures must create their OpenGL objects in SetUp(), after:
//   OpenGLTest::SetUp(); if (!HasOpenGL()) return;
class OpenGLTest : public testing::Test {
protected:
    OpenGLTest();

    ~OpenGLTest() override;

#pragma region Setup

    // Skips the test when there is no OpenGL 4.6 (fails if VISHENGINE_REQUIRE_OPENGL=1).
    void SetUp() override;

    void TearDown() override;

#pragma endregion

    [[nodiscard]] bool HasOpenGL() const;

#pragma region Textures

    // Reads the base level of a 2D texture.
    static PixelImage ReadTexture(uint32_t textureID);

    static int TextureParameter(uint32_t textureID, GLenum parameter);

    // The OpenGL name of a texture (0 when it has not been created).
    static uint32_t TextureID(const Texture& texture);

#pragma endregion

    // Null when there is no OpenGL 4.6.
    GLFWwindow* Window{};

private:
    std::vector<std::string> _errors{};
};
