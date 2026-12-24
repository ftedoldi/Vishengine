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

/**
 * \brief What the texels of an image file hold, which the file does not say.
 */
enum class TextureContent : uint8_t {
    /**
     * \brief Colors, encoded for a display as in nearly every file: the shaders read them as linear numbers. An image of
     *  one channel is a gray.
     */
    Color,

    /**
     * \brief Numbers that are no colors, as the normals of a surface: the shaders read them as they are.
     */
    Data,
};

/**
 * \brief An image on the GPU and how the shaders sample it. One made by default is empty.
 */
class Texture {
public:
    Texture() = default;

    /**
     * \brief Makes a texture of an image that is already on the GPU.
     * \param image The image. It is of the texture from now on.
     * \param sampler How the shaders sample the image.
     * \param hasHoles Whether some of its texels are holes: see VE::Scene::HoleAlpha.
     */
    Texture(GpuImage image, GpuSampler sampler, bool hasHoles = false);

#pragma region Loading

    /**
     * \brief Makes the texture of an image file. Its first row is the top of the image.
     * \param device The GPU device. It outlives the texture.
     * \param path The path to the file.
     * \param content What the texels hold.
     * \return The texture, or why it could not be loaded.
     */
    [[nodiscard]] static std::expected<Texture, std::string> FromFile(GpuDevice& device, const std::filesystem::path& path,
                                                                     TextureContent content = TextureContent::Color);

    /**
     * \brief Makes the texture of an image that is inside the file of a model. Its first row is the top of the image.
     * \param device The GPU device. It outlives the texture.
     * \param texture The image, as Assimp gives it. It is not needed after the call.
     * \param content What the texels hold.
     * \return The texture, or why it could not be loaded.
     */
    [[nodiscard]] static std::expected<Texture, std::string> FromEmbedded(GpuDevice& device, const aiTexture* texture,
                                                                         TextureContent content = TextureContent::Color);

#pragma endregion

    /**
     * \brief Makes the next draws find the texture at a sampler number. An empty one binds nothing.
     * \param commands The commands of the draws.
     * \param binding A sampler number of Bindings.h.
     */
    void Bind(GpuCommands& commands, uint32_t binding) const;

#pragma region Getters

    /**
     * \brief Gives the image of the texture.
     * \return The image, empty when the texture is.
     */
    [[nodiscard]] const GpuImage& GetImage() const;

    /**
     * \brief Tells how the shaders sample the texture.
     * \return The sampler. It means nothing for an empty texture.
     */
    [[nodiscard]] GpuSampler GetSampler() const;

    /**
     * \brief Tells whether the texture has no image.
     * \return Whether the texture is empty.
     */
    [[nodiscard]] bool IsEmpty() const;

    /**
     * \brief Tells whether something can be seen through some texels, as around the leaves of a branch.
     * \return Whether some texels are holes: see VE::Scene::HoleAlpha.
     */
    [[nodiscard]] bool HasHoles() const;

#pragma endregion

private:
    GpuImage _image{};

    GpuSampler _sampler{};

    bool _hasHoles{false};
};
