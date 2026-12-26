#pragma once

#include "Platform/EnumFlags.h"
#include "Platform/Gpu/GpuDevice.h"
#include "Platform/Gpu/GpuFormat.h"
#include "Platform/Gpu/VulkanMemory.h"

#include <cstdint>
#include <vector>

/**
 * \brief What an image is used for. Any image can also be copied from and to.
 */
enum class GpuImageUsage : uint32_t {
    Sampled = 1,
    ColorAttachment = 2,
    DepthAttachment = 4,

    /**
     * \brief A compute shader writes it, one level at a time: see GpuCommands::BindStorageImage().
     */
    Storage = 8,
};

template<>
inline constexpr bool VE::IsFlags<GpuImageUsage>{true};

/**
 * \brief What an image is like: its size, its format and its use.
 */
struct GpuImageSpec {
    /**
     * \brief The width of the first level, in texels.
     */
    uint32_t Width{};

    /**
     * \brief The height of the first level, in texels.
     */
    uint32_t Height{};

    GpuFormat Format{GpuFormat::RGBA8};

    /**
     * \brief How many levels its mipmap chain has, the first one included.
     */
    uint32_t MipLevels{1};

    GpuImageUsage Usage{GpuImageUsage::Sampled};

    /**
     * \brief How many samples each texel has: 1, or 4 for an image that is drawn on and whose edges are to be smooth. Then it
     *  has one level.
     */
    uint32_t Samples{1};

    /**
     * \brief Whether it is a cube map: six square images, one for each side of a cube, that the shaders read by direction.
     */
    bool IsCube{false};
};

/**
 * \brief A 2D image of the GPU, or a cube map. One made by default holds none.
 */
class GpuImage {
public:
    GpuImage() = default;

    /**
     * \brief Makes an image, whose contents are undefined.
     * \param device The GPU device. It outlives the image.
     * \param spec What the image is like.
     */
    GpuImage(GpuDevice& device, const GpuImageSpec& spec);

    /**
     * \brief Wraps an image that something else owns, such as one of a window: it is not destroyed with this.
     * \param device The GPU device. It outlives the image.
     * \param image The image to wrap. It lives until the GPU is done with it.
     * \param spec What the image is like.
     * \return The image, used as any other.
     */
    [[nodiscard]] static GpuImage Wrap(GpuDevice& device, VkImage image, const GpuImageSpec& spec);

    ~GpuImage();

    GpuImage(const GpuImage&) = delete("an image has one owner");

    GpuImage& operator=(const GpuImage&) = delete("an image has one owner");

    GpuImage(GpuImage&& other) noexcept;

    GpuImage& operator=(GpuImage&& other) noexcept;

#pragma region Getters

    /**
     * \brief Tells this image from every other of the device, also from the ones that were destroyed.
     * \return A number that stays the same when the image is moved, 0 for an empty one.
     */
    [[nodiscard]] uint64_t GetId() const;

    /**
     * \brief Gives the Vulkan image.
     * \return The handle, null for an empty image.
     */
    [[nodiscard]] VkImage GetHandle() const;

    /**
     * \brief Gives the view of all of the image.
     * \return The handle, null for an empty image.
     */
    [[nodiscard]] VkImageView GetView() const;

    /**
     * \brief Gives the view of one level of an image that is used as Storage.
     * \param level The level, 0 for the largest one.
     * \return The handle.
     */
    [[nodiscard]] VkImageView GetLevelView(uint32_t level) const;

    /**
     * \brief Tells what the texels of the image hold.
     * \return The format of the image.
     */
    [[nodiscard]] GpuFormat GetFormat() const;

    /**
     * \brief Tells what the image is used for.
     * \return The uses, as the description says.
     */
    [[nodiscard]] GpuImageUsage GetUsage() const;

    /**
     * \brief Tells how wide the image is.
     * \return The width of the first level, in texels.
     */
    [[nodiscard]] uint32_t GetWidth() const;

    /**
     * \brief Tells how many images of the same size it is made of.
     * \return 6 for a cube map, or 1.
     */
    [[nodiscard]] uint32_t GetLayers() const;

    /**
     * \brief Tells how high the image is.
     * \return The height of the first level, in texels.
     */
    [[nodiscard]] uint32_t GetHeight() const;

    /**
     * \brief Tells how many levels the mipmap chain of the image has.
     * \return The number of levels, the first one included.
     */
    [[nodiscard]] uint32_t GetMipLevels() const;

    /**
     * \brief Tells how many samples each texel of the image has.
     * \return The number of samples, 1 for most images.
     */
    [[nodiscard]] uint32_t GetSamples() const;

    /**
     * \brief Tells whether the image holds depths.
     * \return Whether the texels are depths.
     */
    [[nodiscard]] bool IsDepth() const;

    /**
     * \brief Tells whether the shaders can read the image.
     * \return Whether the image is used for that.
     */
    [[nodiscard]] bool IsSampled() const;

    /**
     * \brief Tells whether this holds no image.
     * \return Whether it is empty.
     */
    [[nodiscard]] bool IsEmpty() const;

#pragma endregion

private:
    GpuImage(GpuDevice& device, const GpuImageSpec& spec, VE::Vulkan::UniqueImage image);

    // Lets go of the image, which commands that were recorded may still use.
    void _release();

    GpuDevice* _device{nullptr};

    uint64_t _id{0};

    GpuImageSpec _spec{};

    VE::Vulkan::UniqueImage _image{};

    VE::Vulkan::Unique<VkImageView> _view{};

    // Of each level. None when the image is not written by shaders.
    std::vector<VE::Vulkan::Unique<VkImageView>> _levelViews{};
};
