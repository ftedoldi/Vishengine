#include "Texture.h"

#include "Platform/Gpu/GpuFormat.h"
#include "Platform/Paths.h"
#include "Shaders/GlslShaders/Common/SceneConstants.h"

#define STB_IMAGE_IMPLEMENTATION
// File names are UTF-8 on Windows too.
#define STBI_WINDOWS_UTF8
#include "stb_image.h"

#include <algorithm>
#include <bit>
#include <cstddef>
#include <format>
#include <ranges>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

namespace {

// The texels are rows of channelCount bytes, without padding: a gray, a gray with alpha, a color, a color with alpha.
struct Texels {
    std::span<const uint8_t> Bytes{};
    std::size_t ChannelCount{};
};

// The formats of 3 channels, and the encoded ones of 1 and 2, are not on every GPU: the texels get four.
std::vector<uint8_t> ExpandToFourChannels(const Texels& texels) {
    std::vector<uint8_t> expanded{};
    expanded.reserve(texels.Bytes.size() / texels.ChannelCount * 4);
    for (const auto texel : texels.Bytes | std::views::chunk(texels.ChannelCount)) {
        const bool isGray{texels.ChannelCount < 3};
        const bool hasAlpha{texels.ChannelCount % 2 == 0};
        expanded.insert(expanded.end(), {texel[0], isGray ? texel[0] : texel[1], isGray ? texel[0] : texel[2], hasAlpha ? texel.back() : uint8_t{255}});
    }
    return expanded;
}

// The alpha from which a texel hides what is behind it.
constexpr float OpaqueAlpha{0.9f};

// The share of the texels in between from which a texture is translucent. Only the edges of what was cut out are in between: less than a
// quarter, also for small leaves.
constexpr float TranslucentShare{0.25f};

// The texels have four channels.
TextureAlpha FindAlpha(const std::span<const uint8_t> texels) {
    const auto count{texels.size() / 4};
    std::size_t cutOut{0};
    std::size_t inBetween{0};
    for (const auto byte : texels | std::views::drop(3) | std::views::stride(4)) {
        const auto alpha{static_cast<float>(byte) / 255.f};
        cutOut += alpha < VE::Scene::AlphaCutoff ? 1 : 0;
        inBetween += alpha >= VE::Scene::AlphaCutoff && alpha < OpaqueAlpha ? 1 : 0;
    }
    return {.IsMasked = cutOut > 0, .IsTranslucent = static_cast<float>(inBetween) > TranslucentShare * static_cast<float>(count)};
}

GpuFormat FindFormat(const TextureContent content, const std::size_t channelCount) {
    if (content == TextureContent::Color) {
        return GpuFormat::RGBA8Srgb;
    }
    return channelCount == 1 ? GpuFormat::R8 : channelCount == 2 ? GpuFormat::RG8 : GpuFormat::RGBA8;
}

std::expected<Texture, std::string> MakeFromTexels(GpuDevice& device, const int width, const int height, const int channelCount, const uint8_t* const texels,
                                                   const TextureContent content) {
    if (channelCount < 1 || channelCount > 4) {
        return std::unexpected{std::format("unsupported channel count: {}", channelCount)};
    }
    const Texels source{.Bytes = {texels, static_cast<std::size_t>(width) * height * channelCount}, .ChannelCount = static_cast<std::size_t>(channelCount)};
    const auto format{FindFormat(content, source.ChannelCount)};
    const bool isExpanded{channelCount == 3 || (channelCount < 3 && content == TextureContent::Color)};
    const auto expanded{isExpanded ? ExpandToFourChannels(source) : std::vector<uint8_t>{}};
    const std::span<const uint8_t> data{isExpanded ? std::span<const uint8_t>{expanded} : source.Bytes};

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
    return Texture{std::move(image), sampler, content == TextureContent::Color ? FindAlpha(data) : TextureAlpha{}};
}

}

Texture::Texture(GpuImage image, const GpuSampler sampler, const TextureAlpha alpha) : _image{std::move(image)}, _sampler{sampler}, _alpha{alpha} {}

#pragma region Loading

std::expected<Texture, std::string> Texture::FromFile(GpuDevice& device, const std::filesystem::path& path, const TextureContent content) {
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

    auto texture{MakeFromTexels(device, width, height, channelCount, texels, content)};
    stbi_image_free(texels);
    return std::move(texture).transform_error(describe);
}

std::expected<Texture, std::string> Texture::FromEmbedded(GpuDevice& device, const aiTexture* const texture, const TextureContent content) {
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
        return MakeFromTexels(device, static_cast<int>(texture->mWidth), static_cast<int>(texture->mHeight), 4, texels.data(), content)
            .transform_error(describe);
    }

    int width{};
    int height{};
    int channelCount{};
    auto* const texels{stbi_load_from_memory(reinterpret_cast<const uint8_t*>(texture->pcData), static_cast<int>(texture->mWidth),
                                             &width, &height, &channelCount, 0)};
    if (!texels) {
        return std::unexpected{describe(stbi_failure_reason())};
    }

    auto result{MakeFromTexels(device, width, height, channelCount, texels, content)};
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

TextureAlpha Texture::GetAlpha() const {
    return _alpha;
}

#pragma endregion
