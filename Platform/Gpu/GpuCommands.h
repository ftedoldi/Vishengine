#pragma once

#include "Platform/Gpu/GpuBoundBuffer.h"
#include "Platform/Gpu/GpuBuffer.h"
#include "Platform/Gpu/GpuMemoryHazards.h"
#include "Platform/Gpu/GpuConstants.h"
#include "Platform/Gpu/GpuDevice.h"
#include "Platform/Gpu/GpuHostBuffer.h"
#include "Platform/Gpu/GpuImage.h"
#include "Platform/Gpu/GpuImageLayouts.h"
#include "Platform/Gpu/GpuPipeline.h"
#include "Platform/Gpu/GpuPipelineState.h"
#include "Platform/Gpu/GpuPlaceholders.h"
#include "Platform/Gpu/GpuRasterState.h"
#include "Platform/Gpu/GpuRenderTarget.h"
#include "Platform/Gpu/GpuSampler.h"
#include "Platform/Gpu/GpuShaderBindings.h"
#include "Platform/Gpu/GpuStagingMemory.h"
#include "Platform/Gpu/GpuVertexBindings.h"
#include "Shaders/PushConstants.h"

#include <cstddef>
#include <cstdint>
#include <span>

/**
 * \brief What the recorder did since the device was made, and the memory that it holds now: for a look at what a frame
 *  costs.
 */
struct GpuCommandStatistics {
    /**
     * \brief The barriers between what writes the memory of the GPU and what reads it.
     */
    uint64_t MemoryBarriers{};

    /**
     * \brief The changes of the layout of an image. The ones of a single mip level are not counted.
     */
    uint64_t ImageTransitions{};

    /**
     * \brief The scopes of a render target that were begun.
     */
    uint64_t RenderScopes{};

    /**
     * \brief The size of the staging memory that exists now, in bytes.
     */
    std::size_t StagingBytes{};
};

/**
 * \brief What is asked of the GPU, done in the order it is asked. What is bound stays bound, and what a command writes
 *  the next ones read. See Docs/Rendering.md.
 */
class GpuCommands {
public:
    /**
     * \brief Makes the recorder of a device.
     * \param device The GPU device. It outlives the recorder.
     * \param staging Where what is sent to the GPU waits for the commands that copy it. It outlives the recorder.
     */
    GpuCommands(GpuDevice& device, GpuStagingMemory& staging);

#pragma region Buffers

    /**
     * \brief Writes a part of a buffer, in order with the other commands. With a lot to send, it may wait for the GPU.
     * \param buffer The buffer to write. It must have storage.
     * \param offset Where to write, in bytes from the beginning.
     * \param bytes What to write. It is copied before this returns.
     */
    void Update(const GpuBuffer& buffer, std::size_t offset, std::span<const std::byte> bytes);

    /**
     * \brief Copies a part of a buffer to another, in order with the other commands.
     * \param source The buffer to read. It must have storage.
     * \param sourceOffset Where to read, in bytes from the beginning.
     * \param destination The buffer to write. It must have storage.
     * \param destinationOffset Where to write, in bytes from the beginning.
     * \param bytes How many bytes to copy.
     */
    void Copy(const GpuBuffer& source, std::size_t sourceOffset, const GpuBuffer& destination, std::size_t destinationOffset, std::size_t bytes);

    /**
     * \brief Fills a part of a buffer with a word, again and again.
     * \param buffer The buffer to write. It must have storage.
     * \param offset Where to write, in bytes from the beginning: a multiple of 4.
     * \param bytes How many bytes to write: a multiple of 4.
     * \param word What to fill the part with.
     */
    void Clear(const GpuBuffer& buffer, std::size_t offset, std::size_t bytes, uint32_t word);

    /**
     * \brief Reads a part of a buffer. It waits for the GPU.
     * \param buffer The buffer to read. It must have storage.
     * \param offset Where to read, in bytes from the beginning.
     * \param bytes Filled with what is read, as many bytes as it has.
     */
    void Read(const GpuBuffer& buffer, std::size_t offset, std::span<std::byte> bytes);

    /**
     * \brief Copies a part of a buffer to memory that the CPU reads. It is there when the commands that are recorded
     *  now are done.
     * \param source The buffer to read. It must have storage.
     * \param sourceOffset Where to read, in bytes from the beginning.
     * \param destination Where to copy to, from its beginning. It must be large enough.
     * \param bytes How many bytes to copy, at least one.
     */
    void CopyToHost(const GpuBuffer& source, std::size_t sourceOffset, const GpuHostBuffer& destination, std::size_t bytes);

#pragma endregion

#pragma region Images

    /**
     * \brief Writes a whole mip level of an image, in order with the other commands. With a lot to send, it may wait
     *  for the GPU.
     * \param image The image to write.
     * \param level The level to write, 0 for the largest one.
     * \param texels The texels of the level, rows one after the other with no padding. They are copied before this
     *  returns.
     */
    void Update(const GpuImage& image, uint32_t level, std::span<const std::byte> texels);

    /**
     * \brief Makes the levels of an image after the first from the first.
     * \param image An image of colors, whose first level is written.
     */
    void GenerateMipmaps(const GpuImage& image);

    /**
     * \brief Copies all of an image to another, which may have another size and another format.
     * \param source The image to read. Its texels are neither depths nor integers.
     * \param destination The image to write. Its texels are neither depths nor integers.
     */
    void Blit(const GpuImage& source, const GpuImage& destination);

    /**
     * \brief Reads a part of the first level of an image. It waits for the GPU.
     * \param image The image to read.
     * \param x Where the part begins, in texels from the left.
     * \param y Where the part begins, in texels from the first row.
     * \param width The width of the part, in texels.
     * \param height The height of the part, in texels.
     * \param texels Filled with what is read, rows one after the other with no padding. It is as large as the part.
     */
    void ReadImage(const GpuImage& image, uint32_t x, uint32_t y, uint32_t width, uint32_t height, std::span<std::byte> texels);

    /**
     * \brief Copies a part of the first level of an image to memory that the CPU reads. It is there when the commands
     *  that are recorded now are done.
     * \param image The image to read.
     * \param x Where the part begins, in texels from the left.
     * \param y Where the part begins, in texels from the first row.
     * \param width The width of the part, in texels.
     * \param height The height of the part, in texels.
     * \param destination Where to copy to. It must be large enough, and can take several parts: one wait is enough for
     *  all of them.
     * \param destinationOffset Where to write, in bytes from the beginning: a multiple of the bytes of a texel.
     */
    void CopyToHost(const GpuImage& image, uint32_t x, uint32_t y, uint32_t width, uint32_t height, const GpuHostBuffer& destination,
                    std::size_t destinationOffset = 0);

    /**
     * \brief Leaves an image as the shaders read it, for shaders that are not run from here, like the ones of the
     *  interface of the editor.
     * \param image The image that the shaders will read.
     */
    void PrepareToSample(const GpuImage& image);

    /**
     * \brief Leaves the image of a window ready to be shown.
     * \param image The image of the window.
     */
    void PrepareToPresent(const GpuImage& image);

    /**
     * \brief Lets go of what an image holds: its next use starts from nothing.
     * \param image The image whose contents are not needed any more.
     */
    void Discard(const GpuImage& image);

#pragma endregion

#pragma region Resources of the shaders

    /**
     * \brief Binds a buffer, or a part of it, that the shaders read and write.
     * \param binding The number of Bindings.h at which the shaders find it, one of a storage buffer.
     * \param buffer The buffer to bind. While it has no storage the shaders read zeros.
     * \param offset Where the part begins, in bytes: a multiple of the alignment that the GPU asks for.
     * \param bytes The size of the part, in bytes. By default all that is after the offset.
     */
    void BindStorageBuffer(uint32_t binding, const GpuBuffer& buffer, std::size_t offset = 0, std::size_t bytes = VE::Gpu::WholeBuffer);

    /**
     * \brief Binds a buffer, or a part of it, that the shaders read as a uniform block.
     * \param binding The number of Bindings.h at which the shaders find it, one of a uniform buffer.
     * \param buffer The buffer to bind. While it has no storage the shaders read zeros.
     * \param offset Where the part begins, in bytes: a multiple of the alignment that the GPU asks for.
     * \param bytes The size of the part, in bytes. By default all that is after the offset.
     */
    void BindUniformBuffer(uint32_t binding, const GpuBuffer& buffer, std::size_t offset = 0, std::size_t bytes = VE::Gpu::WholeBuffer);

    /**
     * \brief Binds an image that the shaders read.
     * \param binding The number of Bindings.h at which the shaders find it, one of a sampler.
     * \param image The image to bind: one of depths where the shaders read a shadow map, a
     *  cube map where they read one.
     * \param sampler How the shaders read the image.
     */
    void BindTexture(uint32_t binding, const GpuImage& image, GpuSampler sampler);

    /**
     * \brief Unbinds the image at a number. The shaders read white there, or black where a cube map would be, or that
     *  everything is lit where a shadow map would be.
     * \param binding A number of Bindings.h, one of a sampler.
     */
    void UnbindTexture(uint32_t binding);

    /**
     * \brief Binds a level of an image that a compute shader writes: all the sides of it, for a cube map. The other levels can
     *  be read at the same time.
     * \param binding The number of Bindings.h at which the shaders find it, one of a storage image.
     * \param image The image to bind, which is used as Storage.
     * \param level The level, 0 for the largest one.
     */
    void BindStorageImage(uint32_t binding, const GpuImage& image, uint32_t level = 0);

    /**
     * \brief Binds the buffer that the draws take an attribute of the vertices from.
     * \param binding The place of the attribute in the list of GpuGraphicsState.
     * \param buffer The buffer to bind.
     * \param offset Where the first vertex is, in bytes from the beginning.
     */
    void BindVertexBuffer(uint32_t binding, const GpuBuffer& buffer, std::size_t offset = 0);

    /**
     * \brief Binds the buffer that the draws take the indices from.
     * \param buffer The buffer to bind, with indices of 32 bits.
     */
    void BindIndexBuffer(const GpuBuffer& buffer);

    /**
     * \brief Binds a buffer again, with the storage that it has now, wherever it is bound.
     * \param buffer The buffer whose storage changed.
     */
    void Rebind(const GpuBuffer& buffer);

    /**
     * \brief Unbinds a buffer wherever it is bound. The shaders read zeros where it was.
     * \param buffer The buffer to unbind.
     */
    void Unbind(const GpuBuffer& buffer);

    /**
     * \brief Unbinds an image wherever it is bound. When it is one that is drawn on, the next draw needs another
     *  render target.
     * \param image The image to unbind.
     */
    void Unbind(const GpuImage& image);

#pragma endregion

#pragma region Pipelines and dispatches

    /**
     * \brief Chooses the pipeline of the next draws or of the next dispatches, by its kind.
     * \param pipeline The pipeline to use.
     */
    void Use(const GpuPipeline& pipeline);

    /**
     * \brief Stops using a pipeline: the next draw or dispatch needs another.
     * \param pipeline The pipeline. One that is not in use changes nothing.
     */
    void Unbind(const GpuPipeline& pipeline);

    /**
     * \brief Sets the push constants of the next draws and dispatches.
     * \tparam Constants A struct with the members of the block PushConstants of the shaders.
     * \param constants The values.
     */
    template<VE::PushConstants::Block Constants>
    void SetPushConstants(const Constants& constants);

    /**
     * \brief Runs the compute pipeline in use on groups of its invocations, at most VE::Gpu::MaxDispatchGroups in each
     *  direction.
     * \param groupCountX How many groups there are in the first direction.
     * \param groupCountY How many groups there are in the second direction.
     * \param groupCountZ How many groups there are in the third direction.
     */
    void Dispatch(uint32_t groupCountX, uint32_t groupCountY = 1, uint32_t groupCountZ = 1);

    /**
     * \brief Runs the compute pipeline in use at least once for each element of some rows, in groups of
     *  VE::Compute::GroupSize.
     * \param elementCount How many elements a row has.
     * \param rowCount How many rows there are, each one group high.
     */
    void DispatchFor(uint32_t elementCount, uint32_t rowCount = 1);

#pragma endregion

#pragma region Drawing

    /**
     * \brief Chooses the images that the next draws go on, all of the same size. The viewport becomes the whole of
     *  them.
     * \param colors The images of colors, at most VE::Gpu::MaxColorImages.
     * \param depth The image of depths, null for none.
     */
    void SetRenderTarget(std::span<const GpuImage* const> colors, const GpuImage* depth);

    /**
     * \brief Chooses the part of the render target that is drawn on. It is the whole of it until this is called.
     * \param x Where the part begins, in texels from the left.
     * \param y Where the part begins, in texels from the bottom.
     * \param width The width of the part, in texels.
     * \param height The height of the part, in texels.
     */
    void SetViewport(int32_t x, int32_t y, uint32_t width, uint32_t height);

    /**
     * \brief Clears the images of the render target.
     * \param clear What to clear them to.
     */
    void ClearRenderTarget(const GpuClear& clear);

    /**
     * \brief Chooses whether the draws leave out the triangles that show their back, as they do until this is called.
     * \param cull Whether to leave them out.
     */
    void SetCullBackFaces(bool cull);

    /**
     * \brief Draws on the render target, with the pipeline in use.
     * \param vertexCount How many vertices each instance has.
     * \param instanceCount How many instances to draw.
     * \param firstVertex The number of the first vertex.
     * \param firstInstance The number of the first instance.
     */
    void Draw(uint32_t vertexCount, uint32_t instanceCount = 1, uint32_t firstVertex = 0, uint32_t firstInstance = 0);

    /**
     * \brief Draws on the render target, with the pipeline in use, what a buffer says: the GPU may have written it.
     * \param commands Five integers for each draw (VkDrawIndexedIndirectCommand), one draw after the other.
     * \param offset Where the first draw is, in bytes from the beginning.
     * \param drawCount How many draws there are.
     */
    void DrawIndexedIndirect(const GpuBuffer& commands, std::size_t offset, uint32_t drawCount);

    /**
     * \brief Ends the drawing on the render target, for commands that cannot be among draws. The next draw goes on
     *  with it.
     */
    void EndRendering();

    /**
     * \brief Begins the drawing on the render target, for what draws with commands of its own. It may leave anything
     *  bound.
     * \return The command buffer to record the draws in.
     */
    [[nodiscard]] VkCommandBuffer BeginRenderingForOthers();

#pragma endregion

    /**
     * \brief Tells what the recorder did since the device was made.
     * \return The numbers, up to now.
     */
    [[nodiscard]] GpuCommandStatistics GetStatistics() const;

private:
    // The command buffer of the device. When it is another one than the last time, what is bound is given to it when it is needed.
    [[nodiscard]] VkCommandBuffer _getCommandBuffer();

    // The same, outside of the scope of the render target: for what cannot be inside it, like a copy or a dispatch.
    [[nodiscard]] VkCommandBuffer _getCommandBufferOutsideScope();

    // The same, for something that is done with an image, which its clear comes before.
    [[nodiscard]] VkCommandBuffer _getCommandBufferFor(const GpuImage& image);

    // Does the clear of an image of the render target that no draw followed yet.
    void _finishClearOf(const GpuImage& image);

    // The command buffer lacks everything that is bound.
    void _invalidate();

    // The storage of a buffer, or the placeholder while it has none.
    [[nodiscard]] GpuBoundBuffer _describe(const GpuBuffer& buffer, std::size_t offset, std::size_t bytes) const;

    // Before a draw or a dispatch: the pipeline in use, its push constants and its resources are in the command buffer.
    void _pushState(VkCommandBuffer commandBuffer, GpuPipelineKind kind);

    // Before a dispatch: the images that it may read or write are in their layouts, with what they were to be cleared to.
    void _prepareImages();

    // Before a draw: the scope of the render target is open, with what has to be said outside of it done first.
    [[nodiscard]] VkCommandBuffer _prepareToDraw();

    // Keeps bytes in the staging memory. It may send what was recorded and wait: it is done before the command buffer is asked for.
    [[nodiscard]] GpuStagedBytes _stage(std::span<const std::byte> bytes);

    GpuDevice& _device;

    GpuStagingMemory& _staging;

    // The serial that the command buffer will be sent with.
    uint64_t _serial{0};

    GpuImageLayouts _layouts{};

    GpuMemoryHazards _hazards{};

    GpuPlaceholders _placeholders;

    GpuShaderBindings _bindings;

    GpuVertexBindings _vertexBindings;

    GpuPipelineState _pipelines{};

    GpuRenderTarget _target{};

    GpuRasterState _raster{};

    // Where Read() and ReadImage() copy to.
    GpuHostBuffer _readback;
};

template<VE::PushConstants::Block Constants>
void GpuCommands::SetPushConstants(const Constants& constants) {
    _pipelines.SetPushConstants(std::as_bytes(std::span<const Constants>{&constants, 1}));
}
