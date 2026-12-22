#pragma once

#include "Platform/Gpu/GpuConstants.h"
#include "Platform/Gpu/GpuHostBuffer.h"
#include "Platform/Gpu/GpuImageLayouts.h"
#include "Platform/Gpu/GpuPlaceholders.h"
#include "Platform/Gpu/GpuSampler.h"
#include "Platform/Gpu/GpuStagingMemory.h"
#include "Shaders/GlslShaders/Bindings.h"
#include "Shaders/PushConstants.h"

#include <glm/vec4.hpp>
#include <vulkan/vulkan_core.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

class GpuBuffer;
class GpuDevice;
class GpuImage;
class GpuPipeline;

// What to clear a render target to: the color of each of its color images, and its depth. What is not given is not cleared. An image
// of unsigned integers takes the numbers of the color without their fractions.
struct GpuClear {
    std::optional<glm::vec4> Color{};
    std::optional<float> Depth{};
};

// What the recorder did since the device was made, and what it holds: for the tests, and for a look at what a frame costs.
struct GpuCommandStatistics {
    // Barriers between what wrote buffers and what reads them, or the other way.
    uint64_t BufferBarriers{};
    // Changes of the layout of an image.
    uint64_t ImageTransitions{};
    // Scopes of a render target that were begun.
    uint64_t RenderScopes{};
    // The staging memory that exists now.
    std::size_t StagingBytes{};
};

// What is asked of the GPU, recorded in the command buffer of the device in the order it is asked, as OpenGL does in its context: what
// is bound stays bound, and barriers and layout changes are made when they are needed. See "Phase 1" and "Phase 2" in Docs/Vulkan.md.
class GpuCommands {
public:
    // staging: the memory of the device that the updates too large for a command are copied through.
    GpuCommands(GpuDevice& device, GpuStagingMemory& staging);

#pragma region Buffers

    // Writes bytes in a buffer: glNamedBufferSubData.
    void Update(const GpuBuffer& buffer, std::size_t offset, std::span<const std::byte> bytes);

    // glCopyNamedBufferSubData.
    void Copy(const GpuBuffer& source, std::size_t sourceOffset, const GpuBuffer& destination, std::size_t destinationOffset, std::size_t bytes);

    // Fills bytes of a buffer from offset with a word, again and again: glClearNamedBufferSubData.
    void Clear(const GpuBuffer& buffer, std::size_t offset, std::size_t bytes, uint32_t word);

    // Fills bytes with what the buffer holds from offset. Waits for the GPU, which does everything that was recorded.
    void Read(const GpuBuffer& buffer, std::size_t offset, std::span<std::byte> bytes);

    // Copies bytes of a buffer to memory that the CPU reads, large enough, and does not wait: they are there when the commands that
    // are recorded now are done.
    void CopyToHost(const GpuBuffer& source, std::size_t sourceOffset, const GpuHostBuffer& destination, std::size_t bytes);

#pragma endregion

#pragma region Images

    // Writes the texels of a mip level of an image, rows one after the other with no padding: glTextureSubImage2D.
    void Update(const GpuImage& image, uint32_t level, std::span<const std::byte> texels);

    // Makes the levels after the first from the first: glGenerateTextureMipmap. The image can be sampled after.
    void GenerateMipmaps(const GpuImage& image);

    // Copies all of an image to another, which may have another size and another format of color: glBlitNamedFramebuffer.
    void Blit(const GpuImage& source, const GpuImage& destination);

    // Fills texels with the ones of a part of the first level of an image. Waits for the GPU.
    void ReadImage(const GpuImage& image, uint32_t x, uint32_t y, uint32_t width, uint32_t height, std::span<std::byte> texels);

    // Copies a part of the first level of an image to memory that the CPU reads, from an offset in it that is a multiple of a texel,
    // and does not wait: for several reads with one wait.
    void CopyToHost(const GpuImage& image, uint32_t x, uint32_t y, uint32_t width, uint32_t height, const GpuHostBuffer& destination,
                    std::size_t destinationOffset = 0);

    // Leaves an image as the shaders read it, and returns that layout: for what gives it to shaders of its own (the interface of the
    // editor). An image that is bound or drawn on needs no such call.
    VkImageLayout PrepareToSample(const GpuImage& image);

    // Leaves an image of a window as showing it needs: the swapchain asks for it before the image is presented.
    void PrepareToPresent(const GpuImage& image);

    // What an image holds is not needed any more, and its next use starts from nothing: glInvalidateTexImage. An image says it when it
    // dies, and the swapchain for the image that it takes.
    void Discard(const GpuImage& image);

#pragma endregion

#pragma region Resources of the shaders

    // The buffer, or a part of it, that the shaders find at a number of Bindings.h.
    void BindStorageBuffer(uint32_t binding, const GpuBuffer& buffer, std::size_t offset = 0, std::size_t bytes = VE::Gpu::WholeBuffer);

    void BindUniformBuffer(uint32_t binding, const GpuBuffer& buffer, std::size_t offset = 0, std::size_t bytes = VE::Gpu::WholeBuffer);

    // The image that the shaders find at a sampler number of Bindings.h, read with the sampler. A depth image is read as a shadow map.
    void BindTexture(uint32_t binding, const GpuImage& image, GpuSampler sampler);

    // The buffers that the draws take the vertices and the indices (32 bits) from: glVertexArrayVertexBuffer, glVertexArrayElementBuffer.
    void BindVertexBuffer(uint32_t binding, const GpuBuffer& buffer, std::size_t offset = 0);

    void BindIndexBuffer(const GpuBuffer& buffer);

    // What is bound to a buffer is bound to the storage that it has now, or to nothing until it has some: the buffer says it when its storage changes.
    void Rebind(const GpuBuffer& buffer);

    // Nothing is bound to a buffer any more, as after glDeleteBuffers: the buffer says it when it dies.
    void Unbind(const GpuBuffer& buffer);

    // No number holds an image any more, and it is not the render target any more: the image says it when it dies.
    void Unbind(const GpuImage& image);

#pragma endregion

#pragma region Pipelines and dispatches

    // The pipeline of the next dispatches, or of the next draws: glUseProgram.
    void Use(const GpuPipeline& pipeline);

    // A pipeline is in use no more, and the next dispatch or draw needs another: the pipeline says it when it dies.
    void Unbind(const GpuPipeline& pipeline);

    // The values of the block PushConstants of the pipeline in use.
    template<VE::PushConstants::Block Constants>
    void SetPushConstants(const Constants& constants);

    // Runs the compute pipeline in use on groups of its invocations: glDispatchCompute.
    void Dispatch(uint32_t groupCountX, uint32_t groupCountY = 1, uint32_t groupCountZ = 1);

#pragma endregion

#pragma region Drawing

    // The images that are drawn on, up to four of colors and one of depth: glBindFramebuffer. They have the size of the first one.
    void SetRenderTarget(std::span<const GpuImage* const> colors, const GpuImage* depth);

    // The part of the render target that is drawn on, from its lower left corner: glViewport. The whole of it until it is set.
    void SetViewport(int32_t x, int32_t y, uint32_t width, uint32_t height);

    // Clears the images of the render target: glClear. It is one scope with the draws that follow, when draws follow.
    void ClearRenderTarget(const GpuClear& clear);

    // Whether the draws leave out the triangles that show their back: glEnable(GL_CULL_FACE), which is on until it is set.
    void SetCullBackFaces(bool cull);

    void Draw(uint32_t vertexCount, uint32_t instanceCount = 1, uint32_t firstVertex = 0, uint32_t firstInstance = 0);

    // drawCount commands of the buffer, one after the other from offset, each five integers of indexed drawing: glMultiDrawElementsIndirect.
    void DrawIndexedIndirect(const GpuBuffer& commands, std::size_t offset, uint32_t drawCount);

    // Ends what is open on the render target: its scope, and a clear that no draw followed. What comes next is recorded outside of it.
    // The device asks for it before it sends the commands, and so does what writes commands of its own that cannot be in a scope.
    void EndRendering();

    // The command buffer, with the render target begun: for what draws with commands of its own (the interface of the editor). What it
    // leaves bound is not known after: the next draw binds everything again.
    [[nodiscard]] VkCommandBuffer BeginRenderingForOthers();

#pragma endregion

    [[nodiscard]] GpuCommandStatistics GetStatistics() const;

private:
    // What is bound at a number: a buffer, or an image and its sampler.
    struct Binding {
        VkBuffer Buffer{};
        // The id of the buffer that the storage is of, also while it has none and the storage is the placeholder. 0: of no buffer.
        uint64_t BufferId{};
        VkDeviceSize Offset{};
        VkDeviceSize Range{VK_WHOLE_SIZE};
        VkImage Image{};
        VkImageView View{};
        VkSampler Sampler{};
        VkImageAspectFlags Aspect{};
        VkImageLayout Layout{VK_IMAGE_LAYOUT_UNDEFINED};
        uint32_t Levels{1};
    };

    struct BoundVertexBuffer {
        VkBuffer Buffer{};
        uint64_t BufferId{};
        VkDeviceSize Offset{};
    };

    // An image of the render target, as the commands need it.
    struct TargetImage {
        VkImage Image{};
        VkImageView View{};
        VkImageAspectFlags Aspect{};
        uint32_t Width{};
        uint32_t Height{};
        // Whether it is left in a layout for the shaders after it was drawn on.
        bool IsSampled{false};
        // Whether its texels are integers: what it is cleared to is given as such.
        bool IsUnsignedInteger{false};
    };

    struct RenderTarget {
        std::array<TargetImage, 4> Colors{};
        uint32_t ColorCount{0};
        TargetImage Depth{};
        bool HasDepth{false};
    };

#pragma region Recording

    // The command buffer of the device. When it is another one than the last time, what this pushed in the last one is pushed again.
    [[nodiscard]] VkCommandBuffer _getCommandBuffer();

    void _bindBuffer(uint32_t binding, const GpuBuffer& buffer, std::size_t offset, std::size_t bytes);

    // What is bound to the buffer with an id is bound to a storage, as the buffer newId (0: as nothing).
    void _bindStorage(uint64_t bufferId, VkBuffer storage, uint64_t newId);

    // The storage of a buffer, or the placeholder while it has none.
    [[nodiscard]] VkBuffer _storageOf(const GpuBuffer& buffer) const;

    // What a sampler number holds while no image is bound to it.
    [[nodiscard]] Binding _placeholderOf(uint32_t binding) const;

    // Whether an image is one of those that are drawn on.
    [[nodiscard]] bool _isInTarget(VkImage image) const;

    // Before something that reads or writes buffers: a barrier if what came before wrote them, or read them and this writes.
    void _beforeAccess(bool writes);

    // Before a dispatch or a draw: the pipeline in use, its push constants and its resources are in the command buffer.
    void _prepareToRun(VkPipelineBindPoint bindPoint);

    void _pushDescriptors(VkPipelineBindPoint bindPoint);

    // Before a draw: the render target is begun, with everything that has to be said outside of it done first.
    void _prepareToDraw();

    // Begins the scope of the render target, which clears what is to be cleared.
    void _beginRendering();

    // Ends the scope of the render target, if one is begun: for what cannot be inside it, like a copy.
    void _endRendering();

    // Clears what is to be cleared now, in a scope of its own: when the target changes, or the commands end.
    void _flushClear();

    // The same when the image is one of the target, before something else is done with it.
    void _flushClearOf(VkImage image);

    void _transition(const GpuImage& image, VkImageLayout layout);

    void _transitionImage(VkImage image, VkImageAspectFlags aspect, uint32_t levels, VkImageLayout layout);

    // Keeps bytes in the staging memory. It may send what was recorded and wait: it is done before the command buffer is asked for.
    [[nodiscard]] GpuStagedBytes _stage(std::span<const std::byte> bytes);

    // After a copy to memory that the CPU reads: what the copy wrote is there for the CPU when the GPU is done.
    void _makeReadableByHost();

    // After a copy to the readback memory: sends what is recorded, waits, and copies what is there into bytes.
    void _finishRead(std::span<std::byte> bytes);

    void _sendPushConstants(std::span<const std::byte> bytes);

#pragma endregion

    GpuDevice& _device;

    // The command buffer of the device, as it was when this last asked for it, and the serial that it will be sent with.
    VkCommandBuffer _commandBuffer{};

    uint64_t _serial{0};

    // What the shaders find at each number: they stay when a command buffer ends, as the bindings of OpenGL stay.
    std::array<Binding, VE::Bindings::BindingCount> _bindings{};

    // Which bindings the descriptors of a bind point lack, since they were pushed: graphics and compute have their own.
    std::array<uint32_t, 2> _dirtyBindings{};

    // The pipeline in use for graphics and for compute (the index is the bind point): it stays when a command buffer ends, as the program
    // of OpenGL stays, and is bound in the next one when it is needed.
    std::array<VkPipeline, 2> _pipelines{};

    // What was bound in the command buffer being recorded.
    std::array<VkPipeline, 2> _boundPipelines{};

    // The values of the push constants, which stay too, and whether the command buffer has them.
    std::array<std::byte, VE::PushConstants::MaxBytes> _pushConstants{};

    std::size_t _pushConstantBytes{0};

    bool _arePushConstantsPushed{false};

    // Something wrote buffers (a copy, an update, a dispatch) since the last barrier.
    bool _hasPendingWrites{false};

    // Something read buffers (a draw, the source of a copy) since the last barrier.
    bool _hasPendingReads{false};

    std::array<BoundVertexBuffer, VE::Gpu::MaxVertexBuffers> _vertexBuffers{};

    BoundVertexBuffer _indexBuffer{};

    bool _areVertexBuffersPushed{false};

    bool _isIndexBufferPushed{false};

    RenderTarget _target{};

    bool _isRendering{false};

    // What the target is cleared to by the next scope that is begun on it, if it was asked.
    std::optional<GpuClear> _pendingClear{};

    // In the lower left origin of OpenGL. None until it is set: the whole target.
    std::optional<VkRect2D> _viewport{};

    bool _isViewportPushed{false};

    bool _cullsBackFaces{true};

    bool _isCullPushed{false};

    GpuImageLayouts _layouts{};

    GpuPlaceholders _placeholders;

    GpuStagingMemory& _staging;

    // Where Read() and ReadImage() copy to, and the CPU reads from.
    GpuHostBuffer _readback;

    GpuCommandStatistics _statistics{};
};

template<VE::PushConstants::Block Constants>
void GpuCommands::SetPushConstants(const Constants& constants) {
    _sendPushConstants(std::as_bytes(std::span<const Constants>{&constants, 1}));
}
