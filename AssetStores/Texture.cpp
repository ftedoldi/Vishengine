#include "Texture.h"

#include "Core/Log.h"
#include "Platform/Paths.h"

#define STB_IMAGE_IMPLEMENTATION
// File names are UTF-8 on Windows too.
#define STBI_WINDOWS_UTF8
#include "stb_image.h"

#include <assimp/texture.h>
#include <glad/gl.h>

#include <algorithm>
#include <bit>
#include <format>
#include <string_view>
#include <utility>
#include <vector>

Texture::~Texture() {
    if (_id != 0) {
        glDeleteTextures(1, &_id);
    }
}

Texture::Texture(Texture&& other) noexcept : _id{std::exchange(other._id, 0)} {}

Texture& Texture::operator=(Texture&& other) noexcept {
    if (this != &other) {
        if (_id != 0) {
            glDeleteTextures(1, &_id);
        }
        _id = std::exchange(other._id, 0);
    }
    return *this;
}

#pragma region Loading

std::expected<Texture, std::string> Texture::FromFile(const std::filesystem::path& path) {
    const auto describe{[&path](const std::string_view reason) {
        return std::format("Failed to load a texture: {} ({})", Paths::ToUtf8(path), reason);
    }};

    int width{};
    int height{};
    int channelCount{};
    auto* const texels{stbi_load(Paths::ToUtf8(path).c_str(), &width, &height, &channelCount, 0)};
    if (!texels) {
        return std::unexpected{describe(stbi_failure_reason())};
    }

    auto texture{_fromTexels(width, height, channelCount, texels)};
    stbi_image_free(texels);
    return std::move(texture).transform_error(describe);
}

std::expected<Texture, std::string> Texture::FromEmbedded(const aiTexture* const texture) {
    const auto describe{[](const std::string_view reason) {
        return std::format("Failed to load an embedded texture: {}", reason);
    }};

    // A height of 0 marks an image file (mWidth is its size in bytes); otherwise the data are plain BGRA texels.
    if (texture->mHeight != 0) {
        std::vector<uint8_t> texels{};
        const auto texelCount{static_cast<std::size_t>(texture->mWidth) * texture->mHeight};
        texels.reserve(texelCount * 4);
        for (std::size_t i{0}; i < texelCount; ++i) {
            const auto& texel{texture->pcData[i]};
            texels.insert(texels.end(), {texel.r, texel.g, texel.b, texel.a});
        }
        return _fromTexels(static_cast<int>(texture->mWidth), static_cast<int>(texture->mHeight), 4, texels.data()).transform_error(describe);
    }

    int width{};
    int height{};
    int channelCount{};
    auto* const texels{stbi_load_from_memory(reinterpret_cast<const uint8_t*>(texture->pcData), static_cast<int>(texture->mWidth),
                                             &width, &height, &channelCount, 0)};
    if (!texels) {
        return std::unexpected{describe(stbi_failure_reason())};
    }

    auto result{_fromTexels(width, height, channelCount, texels)};
    stbi_image_free(texels);
    return std::move(result).transform_error(describe);
}

#pragma endregion

void Texture::BindTexture(const uint32_t textureUnit) const {
    glBindTextureUnit(textureUnit, _id);
}

std::expected<Texture, std::string> Texture::_fromTexels(const int width, const int height, const int channelCount, const uint8_t* const texels) {
    GLenum sizedInternalFormat{};
    GLenum format{};

    switch (channelCount) {
        case 1:
            format = GL_RED;
            sizedInternalFormat = GL_R8;
            break;
        case 2:
            format = GL_RG;
            sizedInternalFormat = GL_RG8;
            break;
        case 3:
            format = GL_RGB;
            sizedInternalFormat = GL_RGB8;
            break;
        case 4:
            format = GL_RGBA;
            sizedInternalFormat = GL_RGBA8;
            break;
        default:
            return std::unexpected{std::format("unsupported channel count: {}", channelCount)};
    }

    Texture texture{};
    glCreateTextures(GL_TEXTURE_2D, 1, &texture._id);

    // TODO: remove magic numbers with actual parameters
    glTextureParameteri(texture._id, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTextureParameteri(texture._id, GL_TEXTURE_WRAP_T, GL_REPEAT);

    glTextureParameteri(texture._id, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTextureParameteri(texture._id, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    // The full mipmap chain, down to 1 x 1.
    const auto levels{static_cast<GLsizei>(std::bit_width(static_cast<uint32_t>(std::max(width, height))))};
    glTextureStorage2D(texture._id, levels, sizedInternalFormat, width, height);

    // The rows are tightly packed, while OpenGL expects them to be aligned to 4 bytes by default.
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTextureSubImage2D(texture._id, 0, 0, 0, width, height, format, GL_UNSIGNED_BYTE, texels);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);

    glGenerateTextureMipmap(texture._id);
    return texture;
}
