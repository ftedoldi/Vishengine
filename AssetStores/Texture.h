#pragma once

#include "Platform/Gpu/GpuCommands.h"
#include "Platform/Gpu/GpuDevice.h"
#include "Platform/Gpu/GpuImage.h"
#include "Platform/Gpu/GpuSampler.h"

#include <assimp/texture.h>

#include <cstdint>
#include <expected>
#include <filesystem>
#include <string>

/// @brief An image on the GPU and how the shaders sample it. One made by default is empty.
class Texture {
public:
    Texture() = default;

#pragma region Loading

    /// @brief The texture of an image file. Its first row is the top of the image.
    /// @return The texture, or why it could not be loaded.
    [[nodiscard]] static std::expected<Texture, std::string> FromFile(GpuDevice& device, const std::filesystem::path& path);

    /// @brief The texture of an image that is inside the file of a model. Its first row is the top of the image.
    /// @return The texture, or why it could not be loaded.
    [[nodiscard]] static std::expected<Texture, std::string> FromEmbedded(GpuDevice& device, const aiTexture* texture);

#pragma endregion

    /// @brief The shaders find it at a sampler number of Bindings.h. An empty texture binds nothing.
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
