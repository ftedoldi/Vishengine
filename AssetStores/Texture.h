#pragma once

#include "glad/gl.h"
#include <assimp/scene.h>

#include <filesystem>
#include <utility>

class Texture {
public:
    Texture() = default;
    ~Texture();

    Texture(const Texture&) = delete;
    Texture& operator=(const Texture&) = delete;

    Texture(Texture&& other) noexcept : _id{std::exchange(other._id, 0)} {
    }

    Texture& operator=(Texture&& other) noexcept {
        if (this != &other) {
            if (_id) {
                glDeleteTextures(1, &_id);
            }
            _id = std::exchange(other._id, 0);
        }
        return *this;
    }

    // Loads an image file. Like for embedded textures, the first row is the top of the image: the texture coordinates are
    // flipped accordingly when a model is imported.
    void Create(const std::filesystem::path& path);

    void CreateEmbeddedTexture(const aiTexture* texture);

	void BindTexture(unsigned texNum) const;

private:
    void _createTexture(int textureWidth, int textureHeight, int nrChannels, const uint8_t* textureData);

    unsigned _id{0};
};