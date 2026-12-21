#pragma once

#include "Platform/GpuStagingMemory.h"
#include "Shaders/GlslShaders/Bindings.h"
#include "Shaders/PushConstants.h"

#include <ankerl/unordered_dense.h>
#include <vulkan/vulkan_core.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>

struct VmaAllocation_T;

class GpuBuffer;
class GpuDevice;
class GpuImage;
class GpuPipeline;

// What to clear a render target to: the color of each of its color images (a float, or an unsigned integer for the images of such
// formats), and its depth. What is not given is not cleared.
struct GpuClear {
    std::optional<VkClearColorValue> Color{};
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

// What is asked of the GPU, recorded in the command buffer of the device in the order it is asked: the buffers and the images that are
// written and copied, the resources that the shaders find at their numbers (as glBindBufferBase and glBindTextureUnit), the pipeline in
// use, its push constants, the images that are drawn on, and the dispatches and the draws. Nothing is sent until the device submits.
// OpenGL does all of this in the context, one call after the other.
// Barriers and layout changes are made as they are needed, without the caller saying so: what was written is seen by what comes next. See
// "Phase 1" and "Phase 2" in Docs/Vulkan.md.
class GpuCommands {
public:
    explicit GpuCommands(GpuDevice& device);

    ~GpuCommands();

    GpuCommands(const GpuCommands&) = delete("owns the staging memory");

    GpuCommands& operator=(const GpuCommands&) = delete("owns the staging memory");

    GpuCommands(GpuCommands&&) = delete("the device refers to it");

    GpuCommands& operator=(GpuCommands&&) = delete("the device refers to it");

    static constexpr std::size_t WholeBuffer{std::numeric_limits<std::size_t>::max()};

#pragma region Buffers

    // Writes bytes in a buffer: glNamedBufferSubData.
    void Update(const GpuBuffer& buffer, std::size_t offset, std::span<const std::byte> bytes);

    // glCopyNamedBufferSubData.
    void Copy(const GpuBuffer& source, std::size_t sourceOffset, const GpuBuffer& destination, std::size_t destinationOffset, std::size_t bytes);

    // Fills bytes of a buffer from offset with a word, again and again: glClearNamedBufferSubData.
    void Clear(const GpuBuffer& buffer, std::size_t offset, std::size_t bytes, uint32_t word);

    // Fills bytes with what the buffer holds from offset. Waits for the GPU, which does everything that was recorded.
    void Read(const GpuBuffer& buffer, std::size_t offset, std::span<std::byte> bytes);

    // Copies bytes of a buffer to memory that the CPU reads (made by whoever asks), and does not wait: it is there when the commands that
    // are recorded now are done.
    void CopyToHost(const GpuBuffer& source, std::size_t sourceOffset, VkBuffer hostBuffer, std::size_t bytes);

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

    // Changes what the GPU can do with an image: the layout. It is made when an image is bound or drawn on, so this is for the rest.
    void Transition(const GpuImage& image, VkImageLayout layout);

#pragma endregion

#pragma region Resources of the shaders

    // The buffer, or a part of it, that the shaders find at a number of Bindings.h.
    void BindStorageBuffer(uint32_t binding, const GpuBuffer& buffer, std::size_t offset = 0, std::size_t bytes = WholeBuffer);

    void BindUniformBuffer(uint32_t binding, const GpuBuffer& buffer, std::size_t offset = 0, std::size_t bytes = WholeBuffer);

    // The image that the shaders find at a sampler number of Bindings.h, read with the sampler. A depth image is read as a shadow map.
    void BindTexture(uint32_t binding, const GpuImage& image, VkSampler sampler);

    // The buffers that the draws take the vertices and the indices (32 bits) from: glVertexArrayVertexBuffer, glVertexArrayElementBuffer.
    void BindVertexBuffer(uint32_t binding, const GpuBuffer& buffer, std::size_t offset = 0);

    void BindIndexBuffer(const GpuBuffer& buffer);

#pragma endregion

#pragma region Pipelines and dispatches

    // The pipeline of the next dispatches, or of the next draws: glUseProgram.
    void Use(const GpuPipeline& pipeline);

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

    // Clears the images of the render target: glClear.
    void ClearRenderTarget(const GpuClear& clear);

    // Whether the draws leave out the triangles that show their back: glEnable(GL_CULL_FACE), which is on until it is set.
    void SetCullBackFaces(bool cull);

    void Draw(uint32_t vertexCount, uint32_t instanceCount = 1, uint32_t firstVertex = 0, uint32_t firstInstance = 0);

    // drawCount commands of the buffer, one after the other from offset, each five integers of indexed drawing: glMultiDrawElementsIndirect.
    void DrawIndexedIndirect(const GpuBuffer& commands, std::size_t offset, uint32_t drawCount);

    // Ends the scope of the render target, if one is begun: for what cannot be inside it, like a reset of queries.
    void EndRendering();

    // The command buffer, with the render target begun: for what draws with commands of its own (the interface of the editor). What it
    // leaves bound is not known after: the next draw binds everything again.
    [[nodiscard]] VkCommandBuffer BeginRenderingForOthers();

#pragma endregion

#pragma region For the device and the objects of the GPU

    // The command buffer where this records, begun if it was not. For what records commands of its own.
    [[nodiscard]] VkCommandBuffer GetCommandBuffer();

    // Ends the command buffer and gives it, null if nothing was recorded. The device sends it.
    [[nodiscard]] VkCommandBuffer End();

    // The device sent what was recorded, with this serial.
    void OnSubmitted(uint64_t serial);

    // The GPU is done with the submissions up to this serial.
    void OnCompleted(uint64_t completedSerial);

    // What was bound as oldBuffer is bound as newBuffer (null: as nothing).
    void ReplaceBuffer(VkBuffer oldBuffer, VkBuffer newBuffer);

    // An image is destroyed: nothing is bound to it any more, and its layout is forgotten.
    void ForgetImage(VkImage image, VkImageView view);

    // A pipeline is destroyed: it is in use no more, and the next dispatch or draw needs another.
    void ForgetPipeline(VkPipeline pipeline);

    // Where the commands recorded so far leave an image.
    [[nodiscard]] VkImageLayout GetLayout(VkImage image) const;

    [[nodiscard]] GpuCommandStatistics GetStatistics() const;

#pragma endregion

private:
    // What is bound at a number: a buffer, or an image and its sampler.
    struct Binding {
        VkBuffer Buffer{};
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
    };

    struct RenderTarget {
        std::array<TargetImage, 4> Colors{};
        uint32_t ColorCount{0};
        TargetImage Depth{};
        bool HasDepth{false};
    };

    void _bindBuffer(uint32_t binding, const GpuBuffer& buffer, std::size_t offset, std::size_t bytes);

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

    void _beginRendering(const GpuClear* clear);

    void _endRendering();

    void _transition(const GpuImage& image, VkImageLayout layout);

    void _transitionImage(VkImage image, VkImageAspectFlags aspect, uint32_t levels, VkImageLayout layout);

    // Space in the staging memory. It may send what was recorded and wait: it is asked for before the command buffer is.
    [[nodiscard]] GpuStagingSpace _allocateStaging(std::size_t bytes);

    // The buffer where the CPU reads what the GPU copied to it: large enough.
    void _ensureReadback(std::size_t bytes);

    // After a copy to the readback buffer: sends what is recorded, waits, and copies what is there into bytes.
    void _finishRead(std::span<std::byte> bytes);

    void _sendPushConstants(std::span<const std::byte> bytes);

    void _initializeDummies();

    GpuDevice& _device;

    VkCommandBuffer _commandBuffer{};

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

    // Something read buffers (a draw) since the last barrier.
    bool _hasPendingReads{false};

    std::array<BoundVertexBuffer, 3> _vertexBuffers{};

    VkBuffer _indexBuffer{};

    bool _areVertexBuffersPushed{false};

    bool _isIndexBufferPushed{false};

    RenderTarget _target{};

    bool _isRendering{false};

    // In the lower left origin of OpenGL. None until it is set: the whole target.
    std::optional<VkRect2D> _viewport{};

    bool _isViewportPushed{false};

    bool _cullsBackFaces{true};

    bool _isCullPushed{false};

    // The layout of each image, by the commands recorded so far. An image that is not here is not in any.
    ankerl::unordered_dense::map<VkImage, VkImageLayout> _layouts{};

    // Zeros, for what is bound to nothing or to nothing yet.
    VkBuffer _dummyBuffer{};

    VmaAllocation_T* _dummyAllocation{};

    // A white texel and a far depth: what a sampler number holds before something is bound there. They are kept as plain handles, as the
    // commands cannot make images before they are made.
    VkImage _dummyColor{};

    VkImageView _dummyColorView{};

    VmaAllocation_T* _dummyColorAllocation{};

    VkImage _dummyDepth{};

    VkImageView _dummyDepthView{};

    VmaAllocation_T* _dummyDepthAllocation{};

    VkSampler _dummyColorSampler{};

    VkSampler _dummyDepthSampler{};

    bool _areDummiesInitialized{false};

    GpuStagingMemory _staging;

    GpuCommandStatistics _statistics{};

    // Where Read() copies to, and the CPU reads from.
    VkBuffer _readbackBuffer{};

    VmaAllocation_T* _readbackAllocation{};

    std::byte* _readbackMapped{};

    std::size_t _readbackBytes{0};
};

template<VE::PushConstants::Block Constants>
void GpuCommands::SetPushConstants(const Constants& constants) {
    _sendPushConstants(std::as_bytes(std::span<const Constants>{&constants, 1}));
}
