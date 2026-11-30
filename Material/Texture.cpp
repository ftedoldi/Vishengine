#include "Texture.h"

#include "Core/Log.h"
#include "Platform/Paths.h"

#define STB_IMAGE_IMPLEMENTATION
// File names are UTF-8 on Windows too.
#define STBI_WINDOWS_UTF8
#include "stb_image.h"

#include <algorithm>
#include <bit>
#include <vector>

Texture::~Texture() {
    if (_id) glDeleteTextures(1, &_id);
}

void Texture::Create(const std::filesystem::path& path) {
    int textureWidth{}, textureHeight{}, nrChannels{};

    auto* const textureData{stbi_load(Paths::ToUtf8(path).c_str(), &textureWidth, &textureHeight, &nrChannels, 0)};
    if (!textureData) {
        Log::Error("Failed to load a texture: {} ({})", Paths::ToUtf8(path), stbi_failure_reason());
        return;
    }

    _createTexture(textureWidth, textureHeight, nrChannels, textureData);
    stbi_image_free(textureData);
}

void Texture::BindTexture(const unsigned texNum) const {
    glBindTextureUnit(texNum, _id);
}

void Texture::CreateEmbeddedTexture(const aiTexture* const texture) {
    // A height of 0 marks an image file (mWidth is its size in bytes); otherwise the data are plain BGRA texels.
    if (texture->mHeight != 0) {
        std::vector<uint8_t> texels{};
        const auto texelCount{static_cast<std::size_t>(texture->mWidth) * texture->mHeight};
        texels.reserve(texelCount * 4);
        for (std::size_t i{0}; i < texelCount; ++i) {
            const auto& texel{texture->pcData[i]};
            texels.insert(texels.end(), {texel.r, texel.g, texel.b, texel.a});
        }
        _createTexture(static_cast<int>(texture->mWidth), static_cast<int>(texture->mHeight), 4, texels.data());
        return;
    }

    int textureWidth{}, textureHeight{}, nrChannels{};
    auto* const textureData{stbi_load_from_memory(reinterpret_cast<const uint8_t*>(texture->pcData), static_cast<int>(texture->mWidth),
                                                  &textureWidth, &textureHeight, &nrChannels, 0)};
    if (!textureData) {
        Log::Error("Failed to load an embedded texture: {}", stbi_failure_reason());
        return;
    }

    _createTexture(textureWidth, textureHeight, nrChannels, textureData);
    stbi_image_free(textureData);
}

void Texture::_createTexture(const int textureWidth, const int textureHeight, const int nrChannels, const uint8_t* const textureData) {
    GLenum sizedInternalFormat{};
    GLenum format{};

    switch (nrChannels) {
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
            Log::Error("Unsupported texture channel count: {}", nrChannels);
            return;
    }

    if (_id) {
        glDeleteTextures(1, &_id);
    }
    glCreateTextures(GL_TEXTURE_2D, 1, &_id);

    // TODO: remove magic numbers with actual parameters
    glTextureParameteri(_id, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTextureParameteri(_id, GL_TEXTURE_WRAP_T, GL_REPEAT);

    glTextureParameteri(_id, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTextureParameteri(_id, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    // The full mipmap chain, down to 1 x 1.
    const auto levels{static_cast<GLsizei>(std::bit_width(static_cast<unsigned>(std::max(textureWidth, textureHeight))))};
    glTextureStorage2D(_id, levels, sizedInternalFormat, textureWidth, textureHeight);

    // The rows are tightly packed, while OpenGL expects them to be aligned to 4 bytes by default.
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTextureSubImage2D(_id, 0, 0, 0, textureWidth, textureHeight, format, GL_UNSIGNED_BYTE, textureData);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);

    glGenerateTextureMipmap(_id);
}
