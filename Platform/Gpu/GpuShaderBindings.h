#pragma once

#include "Platform/Gpu/GpuBindingLayout.h"
#include "Platform/Gpu/GpuBindings.h"
#include "Platform/Gpu/GpuBoundBuffer.h"
#include "Platform/Gpu/GpuImageRef.h"
#include "Platform/Gpu/GpuPipeline.h"
#include "Platform/Gpu/GpuPlaceholders.h"

#include <array>
#include <cstdint>
#include <span>

/**
 * \brief What the shaders find at each number of Bindings.h. What is bound stays bound, also in the next command
 *  buffer.
 */
class GpuShaderBindings {
public:
    /**
     * \brief Makes the bindings, where every number holds its placeholder.
     * \param placeholders What the shaders find where nothing is bound. They outlive the bindings.
     */
    explicit GpuShaderBindings(const GpuPlaceholders& placeholders);

#pragma region Binding

    /**
     * \brief Binds a buffer.
     * \param binding The number of Bindings.h at which the shaders find it, one of a buffer.
     * \param buffer The buffer, or the part of it, to bind.
     */
    void BindBuffer(uint32_t binding, const GpuBoundBuffer& buffer);

    /**
     * \brief Binds an image.
     * \param binding The number of Bindings.h at which the shaders find it, one of a sampler.
     * \param texture The image to bind, and its sampler.
     */
    void BindTexture(uint32_t binding, const GpuTextureRef& texture);

    /**
     * \brief Unbinds the image at a number, which holds its placeholder again.
     * \param binding A number of Bindings.h, one of a sampler.
     */
    void UnbindTexture(uint32_t binding);

    /**
     * \brief Binds a level of an image that a compute shader writes.
     * \param binding The number of Bindings.h at which the shaders find it, one of a storage image.
     * \param image The image, and the level.
     */
    void BindStorageImage(uint32_t binding, const GpuStorageImageRef& image);

    /**
     * \brief Binds another storage of a buffer wherever the buffer is bound.
     * \param bufferId The number that tells the buffer from every other.
     * \param storage The storage that the buffer has now.
     */
    void SetStorage(uint64_t bufferId, VkBuffer storage);

    /**
     * \brief Unbinds an image wherever it is bound: the numbers that held it hold their placeholders.
     * \param image The image to unbind.
     */
    void Unbind(VkImage image);

#pragma endregion

#pragma region Recording

    /**
     * \brief Takes note that the command buffer has none of them: another one was begun, or something else bound its
     *  own.
     */
    void Invalidate();

    /**
     * \brief Records the bindings that the next draws or dispatches lack.
     * \param commandBuffer The command buffer to record in.
     * \param layout The layout of the pipelines.
     * \param kind Whether draws or dispatches come next.
     */
    void Push(VkCommandBuffer commandBuffer, const GpuBindingLayout& layout, GpuPipelineKind kind);

#pragma endregion

    /**
     * \brief Gives what the shaders find at the numbers of the samplers.
     * \return The images and their samplers, in the order of their numbers.
     */
    [[nodiscard]] std::span<const GpuTextureRef> GetTextures() const;

    /**
     * \brief Gives what the shaders find at the numbers of the images that they write.
     * \return The levels, in the order of their numbers.
     */
    [[nodiscard]] std::span<const GpuStorageImageRef> GetStorageImages() const;

private:
    void _markDirty(uint32_t binding);

    const GpuPlaceholders& _placeholders;

    std::array<GpuBoundBuffer, VE::Bindings::BufferCount> _buffers{};

    // From the number FirstSamplerBinding on.
    std::array<GpuTextureRef, VE::Bindings::SamplerCount> _textures{};

    // From the number FirstStorageImageBinding on.
    std::array<GpuStorageImageRef, VE::Bindings::StorageImageCount> _storageImages{};

    // The numbers, as bits, that the command buffer lacks. Draws and dispatches have their own: the index is the GpuPipelineKind.
    std::array<uint32_t, 2> _dirty{};
};
