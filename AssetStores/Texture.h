#pragma once

#include "Platform/Gpu/GpuImage.h"
#include "Platform/Gpu/GpuSampler.h"

#include <cstdint>
#include <expected>
#include <filesystem>
#include <string>

struct aiTexture;

class GpuCommands;
class GpuDevice;

// An image on the GPU. A texture made by default is empty: binding it binds nothing.
class Texture {
public:
    Texture() = default;

#pragma region Loading

    // The texture of an image file, or why it could not be loaded. Like for embedded textures, the first row is the top of the
    // image: the texture coordinates are flipped accordingly when a model is imported.
    [[nodiscard]] static std::expected<Texture, std::string> FromFile(GpuDevice& device, const std::filesystem::path& path);

    // The texture of an image that is inside a model file, or why it could not be loaded.
    [[nodiscard]] static std::expected<Texture, std::string> FromEmbedded(GpuDevice& device, const aiTexture* texture);

#pragma endregion

    // The shaders find it at a sampler number of Bindings.h. An empty texture binds nothing.
    void Bind(GpuCommands& commands, uint32_t binding) const;

#pragma region Getters

    [[nodiscard]] const GpuImage& GetImage() const;

    [[nodiscard]] GpuSampler GetSampler() const;

    [[nodiscard]] bool IsEmpty() const;

#pragma endregion

private:
    // The texels are rows of channelCount bytes, without padding.
    [[nodiscard]] static std::expected<Texture, std::string> _fromTexels(GpuDevice& device, int width, int height, int channelCount, const uint8_t* texels);

    GpuImage _image{};

    GpuSampler _sampler{};
};
