#include "GpuCommands.h"

#include "Platform/Gpu/GpuBindingLayout.h"
#include "Platform/Gpu/GpuBindings.h"
#include "Platform/Gpu/GpuImageRef.h"
#include "Platform/Gpu/VulkanBarriers.h"
#include "Platform/Gpu/VulkanTypes.h"
#include "Shaders/GlslShaders/Common/ComputeGroups.h"

#include <vulkan/vulkan.h>

#include <algorithm>
#include <cassert>

namespace {

using VE::Bindings::KindOf;
using VE::Gpu::ReadLayoutOf;
using VE::Gpu::RefTo;

// What vkCmdUpdateBuffer takes inside the command buffer: more goes through the staging memory.
constexpr std::size_t MaxInlineUpdateBytes{8192};

VkImageSubresourceLayers LevelOf(const GpuImage& image, const uint32_t level) {
    return {.aspectMask = VE::Vulkan::AspectOf(image.GetFormat()), .mipLevel = level, .layerCount = 1};
}

VkExtent3D SizeOf(const GpuImage& image, const uint32_t level) {
    return {std::max(1u, image.GetWidth() >> level), std::max(1u, image.GetHeight() >> level), 1};
}

// Copies all of a level to all of another, which may have another size: the texels are filtered.
void RecordBlit(const VkCommandBuffer commandBuffer, const GpuImage& source, const uint32_t sourceLevel, const GpuImage& destination,
                const uint32_t destinationLevel) {
    const auto cornerOf{[](const VkExtent3D size) { return VkOffset3D{static_cast<int32_t>(size.width), static_cast<int32_t>(size.height), 1}; }};
    const VkImageBlit region{
        .srcSubresource = LevelOf(source, sourceLevel),
        .srcOffsets = {{0, 0, 0}, cornerOf(SizeOf(source, sourceLevel))},
        .dstSubresource = LevelOf(destination, destinationLevel),
        .dstOffsets = {{0, 0, 0}, cornerOf(SizeOf(destination, destinationLevel))},
    };
    vkCmdBlitImage(commandBuffer, source.GetHandle(), VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, destination.GetHandle(), VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1,
                   &region, VK_FILTER_LINEAR);
}

}

GpuCommands::GpuCommands(GpuDevice& device, GpuStagingMemory& staging)
    : _device{device}, _staging{staging}, _placeholders{device}, _bindings{_placeholders}, _vertexBindings{_placeholders.GetBuffer()}, _readback{device} {}

#pragma region Buffers

void GpuCommands::Update(const GpuBuffer& buffer, const std::size_t offset, const std::span<const std::byte> bytes) {
    assert(buffer.HasStorage() && offset + bytes.size() <= buffer.GetBytes());
    if (bytes.empty()) {
        return;
    }
    const bool isInline{bytes.size() <= MaxInlineUpdateBytes && offset % 4 == 0 && bytes.size() % 4 == 0};
    const GpuStagedBytes staged{isInline ? GpuStagedBytes{} : _stage(bytes)};
    const VkCommandBuffer commandBuffer{_getCommandBufferOutsideScope()};
    _hazards.BeforeWrite(commandBuffer);
    if (isInline) {
        vkCmdUpdateBuffer(commandBuffer, buffer.GetHandle(), offset, bytes.size(), bytes.data());
    } else {
        const VkBufferCopy region{.srcOffset = staged.Offset, .dstOffset = offset, .size = bytes.size()};
        vkCmdCopyBuffer(commandBuffer, staged.Buffer, buffer.GetHandle(), 1, &region);
    }
    _hazards.AfterWrite();
}

void GpuCommands::Copy(const GpuBuffer& source, const std::size_t sourceOffset, const GpuBuffer& destination, const std::size_t destinationOffset,
                       const std::size_t bytes) {
    assert(source.HasStorage() && destination.HasStorage());
    assert(sourceOffset + bytes <= source.GetBytes() && destinationOffset + bytes <= destination.GetBytes());
    if (bytes == 0) {
        return;
    }
    const VkCommandBuffer commandBuffer{_getCommandBufferOutsideScope()};
    _hazards.BeforeWrite(commandBuffer);
    const VkBufferCopy region{.srcOffset = sourceOffset, .dstOffset = destinationOffset, .size = bytes};
    vkCmdCopyBuffer(commandBuffer, source.GetHandle(), destination.GetHandle(), 1, &region);
    _hazards.AfterWrite();
    _hazards.AfterRead();
}

void GpuCommands::Clear(const GpuBuffer& buffer, const std::size_t offset, const std::size_t bytes, const uint32_t word) {
    assert(buffer.HasStorage() && offset + bytes <= buffer.GetBytes());
    assert(offset % 4 == 0 && bytes % 4 == 0);
    if (bytes == 0) {
        return;
    }
    const VkCommandBuffer commandBuffer{_getCommandBufferOutsideScope()};
    _hazards.BeforeWrite(commandBuffer);
    vkCmdFillBuffer(commandBuffer, buffer.GetHandle(), offset, bytes, word);
    _hazards.AfterWrite();
}

void GpuCommands::Read(const GpuBuffer& buffer, const std::size_t offset, const std::span<std::byte> bytes) {
    if (bytes.empty()) {
        return;
    }
    _readback.Reserve(bytes.size());
    CopyToHost(buffer, offset, _readback, bytes.size());
    _device.FlushAndWait();
    _readback.Read(bytes);
}

void GpuCommands::CopyToHost(const GpuBuffer& source, const std::size_t sourceOffset, const GpuHostBuffer& destination, const std::size_t bytes) {
    assert(source.HasStorage() && sourceOffset + bytes <= source.GetBytes() && bytes > 0 && bytes <= destination.GetBytes());
    const VkCommandBuffer commandBuffer{_getCommandBufferOutsideScope()};
    _hazards.BeforeRead(commandBuffer);
    const VkBufferCopy region{.srcOffset = sourceOffset, .dstOffset = 0, .size = bytes};
    vkCmdCopyBuffer(commandBuffer, source.GetHandle(), destination.GetHandle(), 1, &region);
    VE::Vulkan::RecordHostReadBarrier(commandBuffer);
    _hazards.AfterRead();
}

#pragma endregion

#pragma region Images

void GpuCommands::Update(const GpuImage& image, const uint32_t level, const std::span<const std::byte> texels) {
    assert(!image.IsEmpty() && level < image.GetMipLevels());
    if (texels.empty()) {
        return;
    }
    const GpuStagedBytes staged{_stage(texels)};
    const VkCommandBuffer commandBuffer{_getCommandBufferFor(image)};
    _layouts.Transition(commandBuffer, RefTo(image), VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    const VkBufferImageCopy region{.bufferOffset = staged.Offset, .imageSubresource = LevelOf(image, level), .imageExtent = SizeOf(image, level)};
    vkCmdCopyBufferToImage(commandBuffer, staged.Buffer, image.GetHandle(), VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region);
}

void GpuCommands::GenerateMipmaps(const GpuImage& image) {
    using VE::Gpu::RecordLayoutChange;
    assert(!image.IsEmpty() && !image.IsDepth());
    const VkCommandBuffer commandBuffer{_getCommandBufferFor(image)};
    const GpuImageRef ref{RefTo(image)};
    const VkImageLayout readLayout{ReadLayoutOf(ref)};
    const uint32_t lastLevel{image.GetMipLevels() - 1};
    // Each level is made from the one before, which becomes a source: the last one does not.
    _layouts.Transition(commandBuffer, ref, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    for (uint32_t level{0}; level < lastLevel; ++level) {
        RecordLayoutChange(commandBuffer, ref, level, 1, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
        RecordBlit(commandBuffer, image, level, image, level + 1);
    }
    if (lastLevel > 0) {
        RecordLayoutChange(commandBuffer, ref, 0, lastLevel, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, readLayout);
    }
    RecordLayoutChange(commandBuffer, ref, lastLevel, 1, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, readLayout);
    _layouts.Set(ref.Handle, readLayout);
}

void GpuCommands::Blit(const GpuImage& source, const GpuImage& destination) {
    // The copy is filtered, which only images of colors that are not integers can be.
    assert(!source.IsDepth() && !destination.IsDepth());
    assert(!VE::Formats::IsUnsignedInteger(source.GetFormat()) && !VE::Formats::IsUnsignedInteger(destination.GetFormat()));
    _finishClearOf(source);
    const VkCommandBuffer commandBuffer{_getCommandBufferFor(destination)};
    _layouts.Transition(commandBuffer, RefTo(source), VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
    _layouts.Transition(commandBuffer, RefTo(destination), VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    RecordBlit(commandBuffer, source, 0, destination, 0);
}

void GpuCommands::ReadImage(const GpuImage& image, const uint32_t x, const uint32_t y, const uint32_t width, const uint32_t height,
                            const std::span<std::byte> texels) {
    assert(!texels.empty());
    _readback.Reserve(texels.size());
    CopyToHost(image, x, y, width, height, _readback);
    _device.FlushAndWait();
    _readback.Read(texels);
}

void GpuCommands::CopyToHost(const GpuImage& image, const uint32_t x, const uint32_t y, const uint32_t width, const uint32_t height,
                             const GpuHostBuffer& destination, const std::size_t destinationOffset) {
    assert(!image.IsEmpty() && x + width <= image.GetWidth() && y + height <= image.GetHeight() && width > 0 && height > 0);
    const VkCommandBuffer commandBuffer{_getCommandBufferFor(image)};
    _layouts.Transition(commandBuffer, RefTo(image), VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
    const VkBufferImageCopy region{
        .bufferOffset = destinationOffset,
        .imageSubresource = LevelOf(image, 0),
        .imageOffset = {static_cast<int32_t>(x), static_cast<int32_t>(y), 0},
        .imageExtent = {width, height, 1},
    };
    vkCmdCopyImageToBuffer(commandBuffer, image.GetHandle(), VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, destination.GetHandle(), 1, &region);
    VE::Vulkan::RecordHostReadBarrier(commandBuffer);
}

void GpuCommands::PrepareToSample(const GpuImage& image) {
    _layouts.Transition(_getCommandBufferFor(image), RefTo(image), ReadLayoutOf(RefTo(image)));
}

void GpuCommands::PrepareToPresent(const GpuImage& image) {
    _layouts.Transition(_getCommandBufferFor(image), RefTo(image), VK_IMAGE_LAYOUT_PRESENT_SRC_KHR);
}

void GpuCommands::Discard(const GpuImage& image) {
    // Inside the scope of a render target its images have the layout of the scope: it ends first.
    if (_target.IsOpen() && _target.Has(image.GetHandle())) {
        _target.End(_getCommandBuffer(), _layouts);
    }
    _layouts.Forget(image.GetHandle());
}

#pragma endregion

#pragma region Resources of the shaders

void GpuCommands::BindStorageBuffer(const uint32_t binding, const GpuBuffer& buffer, const std::size_t offset, const std::size_t bytes) {
    assert(KindOf(binding) == GpuBindingKind::StorageBuffer);
    _bindings.BindBuffer(binding, _describe(buffer, offset, bytes));
}

void GpuCommands::BindUniformBuffer(const uint32_t binding, const GpuBuffer& buffer, const std::size_t offset, const std::size_t bytes) {
    assert(KindOf(binding) == GpuBindingKind::UniformBuffer);
    _bindings.BindBuffer(binding, _describe(buffer, offset, bytes));
}

void GpuCommands::BindTexture(const uint32_t binding, const GpuImage& image, const GpuSampler sampler) {
    assert(!image.IsEmpty());
    assert((KindOf(binding) != GpuBindingKind::DepthSampler || image.IsDepth()) && "a sampler that compares reads a depth image");
    assert((KindOf(binding) == GpuBindingKind::CubeSampler) == (image.GetLayers() > 1) && "a cube map has numbers of its own");
    _bindings.BindTexture(binding, {.Image = RefTo(image), .Sampler = sampler.GetHandle()});
}

void GpuCommands::UnbindTexture(const uint32_t binding) {
    _bindings.UnbindTexture(binding);
}

void GpuCommands::BindStorageImage(const uint32_t binding, const GpuImage& image, const uint32_t level) {
    assert(KindOf(binding) == GpuBindingKind::StorageImage && VE::HasAny(image.GetUsage(), GpuImageUsage::Storage));
    _bindings.BindStorageImage(binding, {.Image = RefTo(image), .LevelView = image.GetLevelView(level)});
}

void GpuCommands::BindVertexBuffer(const uint32_t binding, const GpuBuffer& buffer, const std::size_t offset) {
    _vertexBindings.BindVertices(binding, _describe(buffer, offset, VE::Gpu::WholeBuffer));
}

void GpuCommands::BindIndexBuffer(const GpuBuffer& buffer) {
    _vertexBindings.BindIndices(_describe(buffer, 0, VE::Gpu::WholeBuffer));
}

void GpuCommands::Rebind(const GpuBuffer& buffer) {
    const VkBuffer storage{buffer.HasStorage() ? buffer.GetHandle() : _placeholders.GetBuffer()};
    _bindings.SetStorage(buffer.GetId(), storage);
    _vertexBindings.SetStorage(buffer.GetId(), storage);
}

void GpuCommands::Unbind(const GpuBuffer& buffer) {
    // The id is not given to another buffer: what keeps it is as good as unbound.
    _bindings.SetStorage(buffer.GetId(), _placeholders.GetBuffer());
    _vertexBindings.SetStorage(buffer.GetId(), _placeholders.GetBuffer());
}

void GpuCommands::Unbind(const GpuImage& image) {
    if (_target.Has(image.GetHandle())) {
        // What was drawn on it is recorded: its texels may still be copied by commands that are recorded already.
        if (_target.IsOpen()) {
            _target.End(_getCommandBuffer(), _layouts);
        }
        _target.Reset();
    }
    _bindings.Unbind(image.GetHandle());
}

#pragma endregion

#pragma region Pipelines and dispatches

void GpuCommands::Use(const GpuPipeline& pipeline) {
    _pipelines.Use(pipeline);
}

void GpuCommands::Unbind(const GpuPipeline& pipeline) {
    _pipelines.Unbind(pipeline);
}

void GpuCommands::Dispatch(const uint32_t groupCountX, const uint32_t groupCountY, const uint32_t groupCountZ) {
    assert(_pipelines.HasPipeline(GpuPipelineKind::Compute));
    if (groupCountX == 0 || groupCountY == 0 || groupCountZ == 0) {
        return;
    }
    assert(groupCountX <= VE::Gpu::MaxDispatchGroups && groupCountY <= VE::Gpu::MaxDispatchGroups && groupCountZ <= VE::Gpu::MaxDispatchGroups);
    _prepareImages();
    const VkCommandBuffer commandBuffer{_getCommandBufferOutsideScope()};
    // A dispatch may read and write any buffer: it follows what was written, and what comes after follows it.
    _hazards.BeforeWrite(commandBuffer);
    _pushState(commandBuffer, GpuPipelineKind::Compute);
    vkCmdDispatch(commandBuffer, groupCountX, groupCountY, groupCountZ);
    _hazards.AfterWrite();
}

void GpuCommands::DispatchFor(const uint32_t elementCount, const uint32_t rowCount) {
    Dispatch((elementCount + VE::Compute::GroupSize - 1) / VE::Compute::GroupSize, rowCount);
}

#pragma endregion

#pragma region Drawing

void GpuCommands::SetRenderTarget(const std::span<const GpuImage* const> colors, const GpuImage* const depth) {
    // What the target that goes was to be cleared to is not lost.
    EndRendering();
    _target.Set(colors, depth);
    _raster.ResetViewport();
}

void GpuCommands::SetViewport(const int32_t x, const int32_t y, const uint32_t width, const uint32_t height) {
    _raster.SetViewport(x, y, width, height);
}

void GpuCommands::ClearRenderTarget(const GpuClear& clear) {
    // Left to the scope that the next draw begins, which clears and draws in one.
    if (_target.IsOpen()) {
        _target.End(_getCommandBuffer(), _layouts);
    }
    _target.Clear(clear);
}

void GpuCommands::SetCullBackFaces(const bool cull) {
    _raster.SetCullBackFaces(cull);
}

void GpuCommands::Draw(const uint32_t vertexCount, const uint32_t instanceCount, const uint32_t firstVertex, const uint32_t firstInstance) {
    vkCmdDraw(_prepareToDraw(), vertexCount, instanceCount, firstVertex, firstInstance);
}

void GpuCommands::DrawIndexedIndirect(const GpuBuffer& commands, const std::size_t offset, const uint32_t drawCount) {
    assert(commands.HasStorage());
    if (drawCount > 0) {
        vkCmdDrawIndexedIndirect(_prepareToDraw(), commands.GetHandle(), offset, drawCount, sizeof(VkDrawIndexedIndirectCommand));
    }
}

void GpuCommands::EndRendering() {
    // A clear that no draw followed is done all the same, in a scope of its own.
    if (_target.HasPendingClear()) {
        _target.Begin(_getCommandBuffer(), _layouts);
    }
    if (_target.IsOpen()) {
        _target.End(_getCommandBuffer(), _layouts);
    }
}

VkCommandBuffer GpuCommands::BeginRenderingForOthers() {
    const VkCommandBuffer commandBuffer{_getCommandBuffer()};
    _target.Begin(commandBuffer, _layouts);
    // What the others bind and set is not ours: the next draw gives everything again.
    _invalidate();
    return commandBuffer;
}

#pragma endregion

GpuCommandStatistics GpuCommands::GetStatistics() const {
    return {
        .MemoryBarriers = _hazards.GetBarrierCount(),
        .ImageTransitions = _layouts.GetTransitionCount(),
        .RenderScopes = _target.GetScopeCount(),
        .StagingBytes = _staging.GetBytes(),
    };
}

VkCommandBuffer GpuCommands::_getCommandBuffer() {
    const VkCommandBuffer commandBuffer{_device.GetCommandBuffer()};
    // The serial changes when the device sends: the command buffer is another one.
    if (const uint64_t serial{_device.GetCurrentSerial()}; serial != _serial) {
        _serial = serial;
        _invalidate();
        if (!_placeholders.IsFilled()) {
            _placeholders.Fill(commandBuffer, _layouts);
            _hazards.AfterWrite();
        }
    }
    return commandBuffer;
}

VkCommandBuffer GpuCommands::_getCommandBufferOutsideScope() {
    const VkCommandBuffer commandBuffer{_getCommandBuffer()};
    _target.End(commandBuffer, _layouts);
    return commandBuffer;
}

VkCommandBuffer GpuCommands::_getCommandBufferFor(const GpuImage& image) {
    _finishClearOf(image);
    return _getCommandBufferOutsideScope();
}

void GpuCommands::_finishClearOf(const GpuImage& image) {
    if (_target.HasPendingClear() && _target.Has(image.GetHandle())) {
        EndRendering();
    }
}

void GpuCommands::_invalidate() {
    _pipelines.Invalidate();
    _bindings.Invalidate();
    _vertexBindings.Invalidate();
    _raster.Invalidate();
}

GpuBoundBuffer GpuCommands::_describe(const GpuBuffer& buffer, const std::size_t offset, const std::size_t bytes) const {
    return {
        .Id = buffer.GetId(),
        .Storage = buffer.HasStorage() ? buffer.GetHandle() : _placeholders.GetBuffer(),
        .Offset = offset,
        .Range = bytes == VE::Gpu::WholeBuffer ? VK_WHOLE_SIZE : bytes,
    };
}

void GpuCommands::_pushState(const VkCommandBuffer commandBuffer, const GpuPipelineKind kind) {
    const GpuBindingLayout& layout{_device.GetBindingLayout()};
    _pipelines.Push(commandBuffer, layout, kind);
    _bindings.Push(commandBuffer, layout, kind);
}

void GpuCommands::_prepareImages() {
    for (const GpuTextureRef& texture : _bindings.GetTextures()) {
        if (_target.HasPendingClear() && _target.Has(texture.Image.Handle)) {
            EndRendering();
        }
    }
    const VkCommandBuffer commandBuffer{_getCommandBufferOutsideScope()};
    for (const GpuTextureRef& texture : _bindings.GetTextures()) {
        _layouts.Transition(commandBuffer, texture.Image, ReadLayoutOf(texture.Image));
    }
    for (const GpuStorageImageRef& written : _bindings.GetStorageImages()) {
        _layouts.Transition(commandBuffer, written.Image, ReadLayoutOf(written.Image));
    }
}

VkCommandBuffer GpuCommands::_prepareToDraw() {
    assert(!_target.IsEmpty() && _pipelines.HasPipeline(GpuPipelineKind::Graphics));
    const VkCommandBuffer commandBuffer{_getCommandBuffer()};

    // Neither a layout nor a barrier is changed inside the scope. An image that is drawn on stays as the target needs it: a pipeline
    // does not sample what it draws on, even when a number still holds it.
    for (const GpuTextureRef& texture : _bindings.GetTextures()) {
        const VkImageLayout layout{ReadLayoutOf(texture.Image)};
        if (_layouts.Get(texture.Image.Handle) != layout && !_target.Has(texture.Image.Handle)) {
            _target.End(commandBuffer, _layouts);
            _layouts.Transition(commandBuffer, texture.Image, layout);
        }
    }
    if (_hazards.HasPendingWrites()) {
        _target.End(commandBuffer, _layouts);
        _hazards.BeforeRead(commandBuffer);
    }

    _target.Begin(commandBuffer, _layouts);
    _pushState(commandBuffer, GpuPipelineKind::Graphics);
    _raster.Push(commandBuffer, _target.GetSize());
    _vertexBindings.Push(commandBuffer);
    _hazards.AfterRead();
    return commandBuffer;
}

GpuStagedBytes GpuCommands::_stage(const std::span<const std::byte> bytes) {
    // A load reads more than the memory should hold at once: what was recorded is sent and waited for, and its memory is used again.
    if (const std::size_t pending{_staging.GetPendingBytes()}; pending > 0 && pending + bytes.size() > VE::Gpu::MaxPendingStagingBytes) {
        _device.FlushAndWait();
    }
    return _staging.Write(bytes);
}
