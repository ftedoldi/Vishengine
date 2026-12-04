#pragma once

#include <cstdint>
#include <expected>
#include <filesystem>
#include <string>

struct aiTexture;

// An image on the GPU. A texture made by default is empty: binding it binds no texture.
class Texture {
public:
    Texture() = default;

    ~Texture();

    Texture(const Texture&) = delete;

    Texture& operator=(const Texture&) = delete;

    Texture(Texture&& other) noexcept;

    Texture& operator=(Texture&& other) noexcept;

#pragma region Loading

    // The texture of an image file, or why it could not be loaded. Like for embedded textures, the first row is the top of the
    // image: the texture coordinates are flipped accordingly when a model is imported.
    [[nodiscard]] static std::expected<Texture, std::string> FromFile(const std::filesystem::path& path);

    // The texture of an image that is inside a model file, or why it could not be loaded.
    [[nodiscard]] static std::expected<Texture, std::string> FromEmbedded(const aiTexture* texture);

#pragma endregion

    void BindTexture(uint32_t textureUnit) const;

private:
    // The texels are rows of channelCount bytes, without padding.
    [[nodiscard]] static std::expected<Texture, std::string> _fromTexels(int width, int height, int channelCount, const uint8_t* texels);

    uint32_t _id{0};
};
