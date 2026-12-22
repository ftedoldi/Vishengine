#pragma once

#include "Platform/Gpu/GpuBoundBuffer.h"
#include "Platform/Gpu/GpuBuffer.h"
#include "Platform/Gpu/GpuBufferHazards.h"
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

/// @brief What the recorder did since the device was made, and what it holds: for the tests, and for a look at what a frame costs.
struct GpuCommandStatistics {
    /// @brief Barriers between what writes buffers and what reads them.
    uint64_t BufferBarriers{};
    /// @brief Changes of the layout of an image.
    uint64_t ImageTransitions{};
    /// @brief Scopes of a render target that were begun.
    uint64_t RenderScopes{};
    /// @brief The staging memory that exists now.
    std::size_t StagingBytes{};
};

/// @brief What is asked of the GPU, done in the order it is asked. What is bound stays bound, and what a command writes the next ones read.
/// @see "Phase 1" and "Phase 2" in Docs/Vulkan.md.
class GpuCommands {
public:
    /// @param staging Where what is sent to the GPU waits for the commands that copy it. It outlives this.
    GpuCommands(GpuDevice& device, GpuStagingMemory& staging);

#pragma region Buffers

    /// @brief Writes bytes in a buffer, from offset on.
    void Update(const GpuBuffer& buffer, std::size_t offset, std::span<const std::byte> bytes);

    void Copy(const GpuBuffer& source, std::size_t sourceOffset, const GpuBuffer& destination, std::size_t destinationOffset, std::size_t bytes);

    /// @brief Fills bytes of a buffer with a word, again and again.
    /// @param offset A multiple of 4, as bytes.
    void Clear(const GpuBuffer& buffer, std::size_t offset, std::size_t bytes, uint32_t word);

    /// @brief Fills bytes with what a buffer holds from offset on.
    /// @note Waits for the GPU.
    void Read(const GpuBuffer& buffer, std::size_t offset, std::span<std::byte> bytes);

    /// @brief Copies bytes of a buffer to memory that the CPU reads: they are there when the commands that are recorded now are done.
    /// @pre The destination is large enough.
    void CopyToHost(const GpuBuffer& source, std::size_t sourceOffset, const GpuHostBuffer& destination, std::size_t bytes);

#pragma endregion

#pragma region Images

    /// @brief Writes the texels of a mip level of an image, rows one after the other with no padding.
    void Update(const GpuImage& image, uint32_t level, std::span<const std::byte> texels);

    /// @brief Makes the levels after the first from the first.
    void GenerateMipmaps(const GpuImage& image);

    /// @brief Copies all of an image to another, which may have another size and another format of color.
    void Blit(const GpuImage& source, const GpuImage& destination);

    /// @brief Fills texels with a part of the first level of an image. x and y are from its first row.
    /// @note Waits for the GPU.
    void ReadImage(const GpuImage& image, uint32_t x, uint32_t y, uint32_t width, uint32_t height, std::span<std::byte> texels);

    /// @brief Copies a part of the first level of an image to memory that the CPU reads, as for a buffer: for several reads with one wait.
    /// @param destinationOffset A multiple of the bytes of a texel.
    void CopyToHost(const GpuImage& image, uint32_t x, uint32_t y, uint32_t width, uint32_t height, const GpuHostBuffer& destination,
                    std::size_t destinationOffset = 0);

    /// @brief Leaves an image as the shaders read it: for shaders that are not run from here, like the ones of the interface of the editor.
    void PrepareToSample(const GpuImage& image);

    /// @brief Leaves the image of a window as showing it needs.
    void PrepareToPresent(const GpuImage& image);

    /// @brief What an image holds is not needed any more: its next use starts from nothing.
    void Discard(const GpuImage& image);

#pragma endregion

#pragma region Resources of the shaders

    /// @brief The buffer, or a part of it, that the shaders find at a number of Bindings.h.
    void BindStorageBuffer(uint32_t binding, const GpuBuffer& buffer, std::size_t offset = 0, std::size_t bytes = VE::Gpu::WholeBuffer);

    void BindUniformBuffer(uint32_t binding, const GpuBuffer& buffer, std::size_t offset = 0, std::size_t bytes = VE::Gpu::WholeBuffer);

    /// @brief The image that the shaders find at a sampler number of Bindings.h. A depth image is read as a shadow map.
    void BindTexture(uint32_t binding, const GpuImage& image, GpuSampler sampler);

    /// @brief The shaders find nothing at a sampler number: they read white there, or that everything is lit where a shadow map would be.
    void UnbindTexture(uint32_t binding);

    /// @brief The buffer that the draws take an attribute of the vertices from. See GpuGraphicsState.
    void BindVertexBuffer(uint32_t binding, const GpuBuffer& buffer, std::size_t offset = 0);

    /// @brief The buffer that the draws take the indices from, of 32 bits.
    void BindIndexBuffer(const GpuBuffer& buffer);

    /// @brief What is bound to a buffer is bound to the storage that it has now.
    void Rebind(const GpuBuffer& buffer);

    /// @brief Nothing is bound to a buffer any more: the shaders read zeros where it was.
    void Unbind(const GpuBuffer& buffer);

    /// @brief Nothing is bound to an image any more, and it is not drawn on.
    void Unbind(const GpuImage& image);

#pragma endregion

#pragma region Pipelines and dispatches

    /// @brief The pipeline of the next dispatches, or of the next draws, by its kind.
    void Use(const GpuPipeline& pipeline);

    /// @brief A pipeline is in use no more: the next dispatch or draw needs another.
    void Unbind(const GpuPipeline& pipeline);

    /// @brief The values of the block PushConstants of the pipelines in use.
    template<VE::PushConstants::Block Constants>
    void SetPushConstants(const Constants& constants);

    /// @brief Runs the compute pipeline in use on groups of its invocations: at most VE::Gpu::MaxDispatchGroups in each direction.
    void Dispatch(uint32_t groupCountX, uint32_t groupCountY = 1, uint32_t groupCountZ = 1);

    /// @brief Runs the compute pipeline in use at least once for each element of a row, in groups of VE::Compute::GroupSize.
    /// @param rowCount The shader is run for as many rows, one group high.
    void DispatchFor(uint32_t elementCount, uint32_t rowCount = 1);

#pragma endregion

#pragma region Drawing

    /// @brief The images that are drawn on, all of the same size.
    /// @param colors At most VE::Gpu::MaxColorImages.
    /// @param depth Null for none.
    void SetRenderTarget(std::span<const GpuImage* const> colors, const GpuImage* depth);

    /// @brief The part of the render target that is drawn on, in texels from its lower left corner. The whole of it until it is set.
    void SetViewport(int32_t x, int32_t y, uint32_t width, uint32_t height);

    void ClearRenderTarget(const GpuClear& clear);

    /// @brief Whether the draws leave out the triangles that show their back, as they do until it is set.
    void SetCullBackFaces(bool cull);

    void Draw(uint32_t vertexCount, uint32_t instanceCount = 1, uint32_t firstVertex = 0, uint32_t firstInstance = 0);

    /// @param commands Five integers for each draw (VkDrawIndexedIndirectCommand), one draw after the other.
    /// @param offset The bytes before the first one.
    void DrawIndexedIndirect(const GpuBuffer& commands, std::size_t offset, uint32_t drawCount);

    /// @brief Ends the drawing on the render target, for commands that cannot be among draws. The next draw goes on with it.
    void EndRendering();

    /// @brief The command buffer, with the render target begun, for what draws with commands of its own. It may leave anything bound.
    [[nodiscard]] VkCommandBuffer BeginRenderingForOthers();

#pragma endregion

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

    // Before a draw: the scope of the render target is open, with what has to be said outside of it done first.
    [[nodiscard]] VkCommandBuffer _prepareToDraw();

    // Keeps bytes in the staging memory. It may send what was recorded and wait: it is done before the command buffer is asked for.
    [[nodiscard]] GpuStagedBytes _stage(std::span<const std::byte> bytes);

    GpuDevice& _device;

    GpuStagingMemory& _staging;

    // The serial that the command buffer will be sent with.
    uint64_t _serial{0};

    GpuImageLayouts _layouts{};

    GpuBufferHazards _hazards{};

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
