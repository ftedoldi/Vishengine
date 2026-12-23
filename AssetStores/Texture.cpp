#include "Texture.h"

#include "Platform/Gpu/GpuFormat.h"
#include "Platform/Paths.h"

#define STB_IMAGE_IMPLEMENTATION
// File names are UTF-8 on Windows too.
#define STBI_WINDOWS_UTF8
#include "stb_image.h"

#include <algorithm>
#include <bit>
#include <format>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

namespace {

// The texels are rows of channelCount bytes, without padding.
std::expected<Texture, std::string> MakeFromTexels(GpuDevice& device, const int width, const int height, const int channelCount, const uint8_t* const texels) {
    if (channelCount < 1 || channelCount > 4) {
        return std::unexpected{std::format("unsupported channel count: {}", channelCount)};
    }

    // The formats of 3 channels are not on every GPU: the texels get a fourth one, opaque.
    GpuFormat format{};
    std::vector<uint8_t> expanded{};
    std::span<const uint8_t> data{texels, static_cast<std::size_t>(width) * height * channelCount};
    switch (channelCount) {
        case 1: format = GpuFormat::R8; break;
        case 2: format = GpuFormat::RG8; break;
        case 3:
            format = GpuFormat::RGBA8;
            expanded.reserve(static_cast<std::size_t>(width) * height * 4);
            for (auto texel{0uz}; texel < static_cast<std::size_t>(width) * height; ++texel) {
                expanded.insert(expanded.end(), {data[texel * 3], data[texel * 3 + 1], data[texel * 3 + 2], uint8_t{255}});
            }
            data = expanded;
            break;
        default: format = GpuFormat::RGBA8; break;
    }

    // The full mipmap chain, down to 1 x 1.
    const auto levels{static_cast<uint32_t>(std::bit_width(static_cast<uint32_t>(std::max(width, height))))};
    GpuImage image{device, {.Width = static_cast<uint32_t>(width), .Height = static_cast<uint32_t>(height), .Format = format, .MipLevels = levels,
                            .Usage = GpuImageUsage::Sampled}};
    // As the materials of a model are usually read: the file of the model may ask for other settings, which are not imported.
    const auto sampler{device.GetSampler({.MinFilter = TextureFilter::Linear,
                                          .MagFilter = TextureFilter::Linear,
                                          .MipmapFilter = TextureFilter::Linear,
                                          .WrapU = TextureWrap::Repeat,
                                          .WrapV = TextureWrap::Repeat,
                                          .UsesMipmaps = true})};
    auto& commands{device.GetCommands()};
    commands.Update(image, 0, std::as_bytes(data));
    commands.GenerateMipmaps(image);
    return Texture{std::move(image), sampler};
}

}

Texture::Texture(GpuImage image, const GpuSampler sampler) : _image{std::move(image)}, _sampler{sampler} {}

#pragma region Loading

std::expected<Texture, std::string> Texture::FromFile(GpuDevice& device, const std::filesystem::path& path) {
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

    auto texture{MakeFromTexels(device, width, height, channelCount, texels)};
    stbi_image_free(texels);
    return std::move(texture).transform_error(describe);
}

std::expected<Texture, std::string> Texture::FromEmbedded(GpuDevice& device, const aiTexture* const texture) {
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
        return MakeFromTexels(device, static_cast<int>(texture->mWidth), static_cast<int>(texture->mHeight), 4, texels.data()).transform_error(describe);
    }

    int width{};
    int height{};
    int channelCount{};
    auto* const texels{stbi_load_from_memory(reinterpret_cast<const uint8_t*>(texture->pcData), static_cast<int>(texture->mWidth),
                                             &width, &height, &channelCount, 0)};
    if (!texels) {
        return std::unexpected{describe(stbi_failure_reason())};
    }

    auto result{MakeFromTexels(device, width, height, channelCount, texels)};
    stbi_image_free(texels);
    return std::move(result).transform_error(describe);
}

#pragma endregion

void Texture::Bind(GpuCommands& commands, const uint32_t binding) const {
    if (!_image.IsEmpty()) {
        commands.BindTexture(binding, _image, _sampler);
    }
}

#pragma region Getters

const GpuImage& Texture::GetImage() const {
    return _image;
}

GpuSampler Texture::GetSampler() const {
    return _sampler;
}

bool Texture::IsEmpty() const {
    return _image.IsEmpty();
}

#pragma endregion
