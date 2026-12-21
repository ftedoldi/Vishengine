#include "GpuCommands.h"

#include "Platform/GpuBindings.h"
#include "Platform/GpuBuffer.h"
#include "Platform/GpuConstants.h"
#include "Platform/GpuDevice.h"
#include "Platform/GpuImage.h"
#include "Platform/GpuPipeline.h"
#include "Platform/VulkanCheck.h"
#include "Platform/VulkanTypes.h"

#include <vulkan/vulkan.h>

#include <algorithm>
#include <cassert>
#include <cstring>
#include <utility>

namespace {

using VE::Bindings::BindingCount;
using VE::Bindings::FirstSamplerBinding;
using VE::Bindings::KindOf;
using VE::Gpu::ReadLayoutOf;
using VE::Vulkan::Check;

// Every number of the shaders, as the bits that say which ones a command buffer lacks.
constexpr uint32_t AllBindings{(1u << BindingCount) - 1};
static_assert(BindingCount < 32, "the bindings that are to be pushed are the bits of a uint32_t");

// What vkCmdUpdateBuffer takes inside the command buffer: more goes through the staging memory.
constexpr std::size_t MaxInlineUpdateBytes{8192};

constexpr VkShaderStageFlags AllShaderStages{VK_SHADER_STAGE_COMPUTE_BIT | VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT};

// Where a barrier of the buffers goes: everything that reads or writes a buffer. What is written by a copy or a shader is read by all.
constexpr VkPipelineStageFlags2 BufferStages{VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT | VK_PIPELINE_STAGE_2_TRANSFER_BIT | VK_PIPELINE_STAGE_2_VERTEX_INPUT_BIT |
                                              VK_PIPELINE_STAGE_2_VERTEX_SHADER_BIT | VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT |
                                              VK_PIPELINE_STAGE_2_DRAW_INDIRECT_BIT};

constexpr VkAccessFlags2 BufferReads{VK_ACCESS_2_SHADER_STORAGE_READ_BIT | VK_ACCESS_2_UNIFORM_READ_BIT | VK_ACCESS_2_TRANSFER_READ_BIT |
                                      VK_ACCESS_2_VERTEX_ATTRIBUTE_READ_BIT | VK_ACCESS_2_INDEX_READ_BIT | VK_ACCESS_2_INDIRECT_COMMAND_READ_BIT};

constexpr VkAccessFlags2 BufferWrites{VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT | VK_ACCESS_2_TRANSFER_WRITE_BIT};

// The index of a bind point in the arrays that have one value for graphics and one for compute.
std::size_t BindPointIndex(const VkPipelineBindPoint bindPoint) {
    return bindPoint == VK_PIPELINE_BIND_POINT_COMPUTE ? 1 : 0;
}

uint32_t LevelSize(const uint32_t size, const uint32_t level) {
    return std::max(1u, size >> level);
}

// A color as an image is cleared to it: floats, or the integers that an image of integers holds.
VkClearColorValue ClearColorOf(const glm::vec4 color, const bool isUnsignedInteger) {
    if (isUnsignedInteger) {
        return {.uint32 = {static_cast<uint32_t>(color.r), static_cast<uint32_t>(color.g), static_cast<uint32_t>(color.b), static_cast<uint32_t>(color.a)}};
    }
    return {.float32 = {color.r, color.g, color.b, color.a}};
}

}

GpuCommands::GpuCommands(GpuDevice& device, GpuStagingMemory& staging) : _device{device}, _placeholders{device}, _staging{staging}, _readback{device} {
    for (uint32_t binding{0}; binding < FirstSamplerBinding; ++binding) {
        _bindings[binding].Buffer = _placeholders.GetBuffer();
    }
    for (uint32_t binding{FirstSamplerBinding}; binding < BindingCount; ++binding) {
        _bindings[binding] = _placeholderOf(binding);
    }
}

#pragma region Buffers

void GpuCommands::Update(const GpuBuffer& buffer, const std::size_t offset, const std::span<const std::byte> bytes) {
    assert(buffer.HasStorage() && offset + bytes.size() <= buffer.GetBytes());
    if (bytes.empty()) {
        return;
    }
    const bool isInline{bytes.size() <= MaxInlineUpdateBytes && offset % 4 == 0 && bytes.size() % 4 == 0};
    const GpuStagingSpace staging{isInline ? GpuStagingSpace{} : _allocateStaging(bytes.size())};
    const VkCommandBuffer commandBuffer{_getCommandBuffer()};
    // Copies are not made inside the scope of a render target.
    _endRendering();
    _beforeAccess(true);
    if (isInline) {
        vkCmdUpdateBuffer(commandBuffer, buffer.GetHandle(), offset, bytes.size(), bytes.data());
    } else {
        std::memcpy(staging.Mapped, bytes.data(), bytes.size());
        const VkBufferCopy region{.srcOffset = staging.Offset, .dstOffset = offset, .size = bytes.size()};
        vkCmdCopyBuffer(commandBuffer, staging.Buffer, buffer.GetHandle(), 1, &region);
    }
    _hasPendingWrites = true;
}

void GpuCommands::Copy(const GpuBuffer& source, const std::size_t sourceOffset, const GpuBuffer& destination, const std::size_t destinationOffset,
                       const std::size_t bytes) {
    assert(source.HasStorage() && destination.HasStorage());
    assert(sourceOffset + bytes <= source.GetBytes() && destinationOffset + bytes <= destination.GetBytes());
    if (bytes == 0) {
        return;
    }
    const VkCommandBuffer commandBuffer{_getCommandBuffer()};
    _endRendering();
    _beforeAccess(true);
    const VkBufferCopy region{.srcOffset = sourceOffset, .dstOffset = destinationOffset, .size = bytes};
    vkCmdCopyBuffer(commandBuffer, source.GetHandle(), destination.GetHandle(), 1, &region);
    _hasPendingWrites = true;
    // The source was read: a write to it waits for the copy.
    _hasPendingReads = true;
}

void GpuCommands::Clear(const GpuBuffer& buffer, const std::size_t offset, const std::size_t bytes, const uint32_t word) {
    assert(buffer.HasStorage() && offset + bytes <= buffer.GetBytes());
    assert(offset % 4 == 0 && bytes % 4 == 0);
    if (bytes == 0) {
        return;
    }
    const VkCommandBuffer commandBuffer{_getCommandBuffer()};
    _endRendering();
    _beforeAccess(true);
    vkCmdFillBuffer(commandBuffer, buffer.GetHandle(), offset, bytes, word);
    _hasPendingWrites = true;
}

void GpuCommands::Read(const GpuBuffer& buffer, const std::size_t offset, const std::span<std::byte> bytes) {
    assert(buffer.HasStorage() && offset + bytes.size() <= buffer.GetBytes());
    if (bytes.empty()) {
        return;
    }
    _readback.Reserve(bytes.size());
    CopyToHost(buffer, offset, _readback, bytes.size());
    _finishRead(bytes);
}

void GpuCommands::CopyToHost(const GpuBuffer& source, const std::size_t sourceOffset, const GpuHostBuffer& destination, const std::size_t bytes) {
    assert(source.HasStorage() && sourceOffset + bytes <= source.GetBytes() && bytes > 0 && bytes <= destination.GetBytes());
    const VkCommandBuffer commandBuffer{_getCommandBuffer()};
    _endRendering();
    _beforeAccess(false);
    const VkBufferCopy region{.srcOffset = sourceOffset, .dstOffset = 0, .size = bytes};
    vkCmdCopyBuffer(commandBuffer, source.GetHandle(), destination.GetHandle(), 1, &region);
    _makeReadableByHost();
    // The source was read: a write to it waits for the copy.
    _hasPendingReads = true;
}

#pragma endregion

#pragma region Images

void GpuCommands::Update(const GpuImage& image, const uint32_t level, const std::span<const std::byte> texels) {
    assert(!image.IsEmpty() && level < image.GetMipLevels());
    if (texels.empty()) {
        return;
    }
    const GpuStagingSpace staging{_allocateStaging(texels.size())};
    std::memcpy(staging.Mapped, texels.data(), texels.size());
    _endRendering();
    _flushClearOf(image.GetHandle());
    const VkCommandBuffer commandBuffer{_getCommandBuffer()};
    _transition(image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    const VkBufferImageCopy region{
        .bufferOffset = staging.Offset,
        .imageSubresource = {.aspectMask = image.GetAspect(), .mipLevel = level, .layerCount = 1},
        .imageExtent = {LevelSize(image.GetWidth(), level), LevelSize(image.GetHeight(), level), 1},
    };
    vkCmdCopyBufferToImage(commandBuffer, staging.Buffer, image.GetHandle(), VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region);
}

void GpuCommands::GenerateMipmaps(const GpuImage& image) {
    assert(!image.IsEmpty() && image.GetMipLevels() > 0);
    _endRendering();
    _flushClearOf(image.GetHandle());
    const VkCommandBuffer commandBuffer{_getCommandBuffer()};
    // Each level is made from the one before: the one before is read, so it becomes a source, and the level it makes is written.
    _transition(image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    const uint32_t levels{image.GetMipLevels()};
    for (uint32_t level{1}; level < levels; ++level) {
        VE::Gpu::RecordLayoutChange(commandBuffer, image.GetHandle(), image.GetAspect(), level - 1, 1, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
        const VkImageBlit region{
            .srcSubresource = {.aspectMask = image.GetAspect(), .mipLevel = level - 1, .layerCount = 1},
            .srcOffsets = {{0, 0, 0}, {static_cast<int32_t>(LevelSize(image.GetWidth(), level - 1)), static_cast<int32_t>(LevelSize(image.GetHeight(), level - 1)), 1}},
            .dstSubresource = {.aspectMask = image.GetAspect(), .mipLevel = level, .layerCount = 1},
            .dstOffsets = {{0, 0, 0}, {static_cast<int32_t>(LevelSize(image.GetWidth(), level)), static_cast<int32_t>(LevelSize(image.GetHeight(), level)), 1}},
        };
        vkCmdBlitImage(commandBuffer, image.GetHandle(), VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, image.GetHandle(), VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region, VK_FILTER_LINEAR);
    }
    // The levels that were read are sources, and the last one is not: all of them are made readable by the shaders.
    if (levels > 1) {
        VE::Gpu::RecordLayoutChange(commandBuffer, image.GetHandle(), image.GetAspect(), 0, levels - 1, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    }
    VE::Gpu::RecordLayoutChange(commandBuffer, image.GetHandle(), image.GetAspect(), levels - 1, 1, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    _layouts.Set(image.GetHandle(), VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
}

void GpuCommands::Blit(const GpuImage& source, const GpuImage& destination) {
    // The copy is filtered, which only images of colors that are not integers can be.
    assert(!source.IsDepth() && !destination.IsDepth());
    assert(!VE::Formats::IsUnsignedInteger(source.GetFormat()) && !VE::Formats::IsUnsignedInteger(destination.GetFormat()));
    _endRendering();
    _flushClearOf(source.GetHandle());
    _flushClearOf(destination.GetHandle());
    const VkCommandBuffer commandBuffer{_getCommandBuffer()};
    _transition(source, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
    _transition(destination, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    const VkImageBlit region{
        .srcSubresource = {.aspectMask = source.GetAspect(), .layerCount = 1},
        .srcOffsets = {{0, 0, 0}, {static_cast<int32_t>(source.GetWidth()), static_cast<int32_t>(source.GetHeight()), 1}},
        .dstSubresource = {.aspectMask = destination.GetAspect(), .layerCount = 1},
        .dstOffsets = {{0, 0, 0}, {static_cast<int32_t>(destination.GetWidth()), static_cast<int32_t>(destination.GetHeight()), 1}},
    };
    vkCmdBlitImage(commandBuffer, source.GetHandle(), VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, destination.GetHandle(), VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region,
                   VK_FILTER_LINEAR);
}

void GpuCommands::ReadImage(const GpuImage& image, const uint32_t x, const uint32_t y, const uint32_t width, const uint32_t height,
                            const std::span<std::byte> texels) {
    assert(!texels.empty());
    _readback.Reserve(texels.size());
    CopyToHost(image, x, y, width, height, _readback, 0);
    _finishRead(texels);
}

void GpuCommands::CopyToHost(const GpuImage& image, const uint32_t x, const uint32_t y, const uint32_t width, const uint32_t height,
                             const GpuHostBuffer& destination, const std::size_t destinationOffset) {
    assert(!image.IsEmpty() && x + width <= image.GetWidth() && y + height <= image.GetHeight() && width > 0 && height > 0);
    _endRendering();
    _flushClearOf(image.GetHandle());
    const VkCommandBuffer commandBuffer{_getCommandBuffer()};
    _transition(image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
    const VkBufferImageCopy region{
        .bufferOffset = destinationOffset,
        .imageSubresource = {.aspectMask = image.GetAspect(), .mipLevel = 0, .layerCount = 1},
        .imageOffset = {static_cast<int32_t>(x), static_cast<int32_t>(y), 0},
        .imageExtent = {width, height, 1},
    };
    vkCmdCopyImageToBuffer(commandBuffer, image.GetHandle(), VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, destination.GetHandle(), 1, &region);
    _makeReadableByHost();
}

VkImageLayout GpuCommands::PrepareToSample(const GpuImage& image) {
    const VkImageLayout layout{ReadLayoutOf(image.IsDepth())};
    _endRendering();
    _flushClearOf(image.GetHandle());
    _transition(image, layout);
    return layout;
}

void GpuCommands::PrepareToPresent(const GpuImage& image) {
    _endRendering();
    _flushClearOf(image.GetHandle());
    _transition(image, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR);
}

void GpuCommands::Discard(const GpuImage& image) {
    // Inside the scope of a render target its images have the layout of the scope: it ends first.
    if (_isInTarget(image.GetHandle())) {
        _endRendering();
    }
    _layouts.Forget(image.GetHandle());
}

#pragma endregion

#pragma region Resources of the shaders

void GpuCommands::BindStorageBuffer(const uint32_t binding, const GpuBuffer& buffer, const std::size_t offset, const std::size_t bytes) {
    assert(KindOf(binding) == GpuBindingKind::StorageBuffer);
    _bindBuffer(binding, buffer, offset, bytes);
}

void GpuCommands::BindUniformBuffer(const uint32_t binding, const GpuBuffer& buffer, const std::size_t offset, const std::size_t bytes) {
    assert(KindOf(binding) == GpuBindingKind::UniformBuffer);
    _bindBuffer(binding, buffer, offset, bytes);
}

void GpuCommands::BindTexture(const uint32_t binding, const GpuImage& image, const GpuSampler sampler) {
    assert(VE::Bindings::IsSampler(binding) && binding < BindingCount && !image.IsEmpty());
    assert((KindOf(binding) != GpuBindingKind::DepthSampler || image.IsDepth()) && "a sampler that compares reads a depth image");
    _bindings[binding] = {.Image = image.GetHandle(),
                          .View = image.GetView(),
                          .Sampler = sampler.GetHandle(),
                          .Aspect = image.GetAspect(),
                          .Layout = ReadLayoutOf(image.IsDepth()),
                          .Levels = image.GetMipLevels()};
    for (auto& dirty : _dirtyBindings) {
        dirty |= 1u << binding;
    }
}

void GpuCommands::BindVertexBuffer(const uint32_t binding, const GpuBuffer& buffer, const std::size_t offset) {
    assert(binding < _vertexBuffers.size());
    _vertexBuffers[binding] = {.Buffer = buffer.HasStorage() ? buffer.GetHandle() : _placeholders.GetBuffer(),
                               .BufferId = buffer.HasStorage() ? buffer.GetId() : 0,
                               .Offset = offset};
    _areVertexBuffersPushed = false;
}

void GpuCommands::BindIndexBuffer(const GpuBuffer& buffer) {
    _indexBuffer = {.Buffer = buffer.HasStorage() ? buffer.GetHandle() : _placeholders.GetBuffer(), .BufferId = buffer.HasStorage() ? buffer.GetId() : 0};
    _isIndexBufferPushed = false;
}

void GpuCommands::Rebind(const GpuBuffer& buffer) {
    assert(buffer.HasStorage());
    _bindStorage(buffer.GetId(), buffer.GetHandle(), buffer.GetId());
}

void GpuCommands::Unbind(const GpuBuffer& buffer) {
    _bindStorage(buffer.GetId(), _placeholders.GetBuffer(), 0);
}

void GpuCommands::Unbind(const GpuImage& image) {
    // An image that is drawn on is not any more: its last commands are recorded first.
    if (_isInTarget(image.GetHandle())) {
        _endRendering();
        _target = {};
        _pendingClear.reset();
    }
    for (uint32_t binding{FirstSamplerBinding}; binding < BindingCount; ++binding) {
        if (_bindings[binding].Image == image.GetHandle() || _bindings[binding].View == image.GetView()) {
            _bindings[binding] = _placeholderOf(binding);
            for (auto& dirty : _dirtyBindings) {
                dirty |= 1u << binding;
            }
        }
    }
}

#pragma endregion

#pragma region Pipelines and dispatches

void GpuCommands::Use(const GpuPipeline& pipeline) {
    _pipelines[BindPointIndex(pipeline.GetBindPoint())] = pipeline.GetHandle();
}

void GpuCommands::Unbind(const GpuPipeline& pipeline) {
    // The command buffer may keep it bound: it is not destroyed before the commands recorded with it are done.
    std::ranges::replace(_pipelines, pipeline.GetHandle(), VkPipeline{});
}

void GpuCommands::Dispatch(const uint32_t groupCountX, const uint32_t groupCountY, const uint32_t groupCountZ) {
    assert(_pipelines[BindPointIndex(VK_PIPELINE_BIND_POINT_COMPUTE)] != VK_NULL_HANDLE);
    if (groupCountX == 0 || groupCountY == 0 || groupCountZ == 0) {
        return;
    }
    const VkCommandBuffer commandBuffer{_getCommandBuffer()};
    // A dispatch is not made inside the scope of a render target.
    _endRendering();
    // A dispatch may read and write any buffer: it follows what was written, and what is written after it follows it.
    _beforeAccess(true);
    _prepareToRun(VK_PIPELINE_BIND_POINT_COMPUTE);
    vkCmdDispatch(commandBuffer, groupCountX, groupCountY, groupCountZ);
    _hasPendingWrites = true;
}

#pragma endregion

#pragma region Drawing

void GpuCommands::SetRenderTarget(const std::span<const GpuImage* const> colors, const GpuImage* const depth) {
    assert(colors.size() <= _target.Colors.size());
    _endRendering();
    // What the target that goes was to be cleared to is not lost.
    _flushClear();
    const auto describe{[](const GpuImage& image) {
        return TargetImage{.Image = image.GetHandle(),
                           .View = image.GetView(),
                           .Aspect = image.GetAspect(),
                           .Width = image.GetWidth(),
                           .Height = image.GetHeight(),
                           .IsSampled = image.IsSampled(),
                           .IsUnsignedInteger = VE::Formats::IsUnsignedInteger(image.GetFormat())};
    }};
    _target = {};
    for (const GpuImage* const color : colors) {
        _target.Colors[_target.ColorCount++] = describe(*color);
    }
    if (depth != nullptr) {
        _target.Depth = describe(*depth);
        _target.HasDepth = true;
    }
    _viewport.reset();
    _isViewportPushed = false;
}

void GpuCommands::SetViewport(const int32_t x, const int32_t y, const uint32_t width, const uint32_t height) {
    _viewport = VkRect2D{.offset = {x, y}, .extent = {width, height}};
    _isViewportPushed = false;
}

void GpuCommands::ClearRenderTarget(const GpuClear& clear) {
    assert(_target.ColorCount > 0 || _target.HasDepth);
    // Left to the scope that the next draw begins, which clears and draws in one. A clear that comes after another adds to it.
    _endRendering();
    if (!_pendingClear) {
        _pendingClear.emplace();
    }
    _pendingClear->Color = clear.Color ? clear.Color : _pendingClear->Color;
    _pendingClear->Depth = clear.Depth ? clear.Depth : _pendingClear->Depth;
}

void GpuCommands::SetCullBackFaces(const bool cull) {
    _cullsBackFaces = cull;
    _isCullPushed = false;
}

void GpuCommands::Draw(const uint32_t vertexCount, const uint32_t instanceCount, const uint32_t firstVertex, const uint32_t firstInstance) {
    const VkCommandBuffer commandBuffer{_getCommandBuffer()};
    _prepareToDraw();
    vkCmdDraw(commandBuffer, vertexCount, instanceCount, firstVertex, firstInstance);
}

void GpuCommands::DrawIndexedIndirect(const GpuBuffer& commands, const std::size_t offset, const uint32_t drawCount) {
    assert(commands.HasStorage());
    if (drawCount == 0) {
        return;
    }
    const VkCommandBuffer commandBuffer{_getCommandBuffer()};
    _prepareToDraw();
    vkCmdDrawIndexedIndirect(commandBuffer, commands.GetHandle(), offset, drawCount, sizeof(VkDrawIndexedIndirectCommand));
}

void GpuCommands::EndRendering() {
    _endRendering();
    // A clear that no draw followed is done all the same.
    _flushClear();
}

VkCommandBuffer GpuCommands::BeginRenderingForOthers() {
    const VkCommandBuffer commandBuffer{_getCommandBuffer()};
    if (!_isRendering) {
        _beginRendering();
    }
    // What the others bind and set is not ours: the next draw gives everything again.
    _boundPipelines.fill(VK_NULL_HANDLE);
    _arePushConstantsPushed = false;
    _dirtyBindings.fill(AllBindings);
    _isViewportPushed = false;
    _isCullPushed = false;
    _areVertexBuffersPushed = false;
    _isIndexBufferPushed = false;
    return commandBuffer;
}

#pragma endregion

GpuCommandStatistics GpuCommands::GetStatistics() const {
    GpuCommandStatistics statistics{_statistics};
    statistics.StagingBytes = _staging.GetBytes();
    return statistics;
}

#pragma region Recording

VkCommandBuffer GpuCommands::_getCommandBuffer() {
    _commandBuffer = _device.GetCommandBuffer();
    // The serial changes when the device sends: the command buffer is another one.
    if (const uint64_t serial{_device.GetCurrentSerial()}; serial != _serial) {
        _serial = serial;
        // What a command buffer finds: no pipeline, no push constants, no descriptors, no state. They are given when they are needed.
        _boundPipelines.fill(VK_NULL_HANDLE);
        _arePushConstantsPushed = false;
        _dirtyBindings.fill(AllBindings);
        _areVertexBuffersPushed = false;
        _isIndexBufferPushed = false;
        _isViewportPushed = false;
        _isCullPushed = false;
        _isRendering = false;
        // What read and wrote buffers stays pending: the GPU may still be doing the command buffer before, which was not waited for.
        if (!_placeholders.IsFilled()) {
            _placeholders.Fill(_commandBuffer, _layouts);
            // The buffer of zeros was written: what reads buffers next waits for it.
            _hasPendingWrites = true;
        }
    }
    return _commandBuffer;
}

void GpuCommands::_bindBuffer(const uint32_t binding, const GpuBuffer& buffer, const std::size_t offset, const std::size_t bytes) {
    _bindings[binding] = {
        .Buffer = buffer.HasStorage() ? buffer.GetHandle() : _placeholders.GetBuffer(),
        .BufferId = buffer.HasStorage() ? buffer.GetId() : 0,
        .Offset = offset,
        .Range = bytes == VE::Gpu::WholeBuffer ? VK_WHOLE_SIZE : bytes,
    };
    for (auto& dirty : _dirtyBindings) {
        dirty |= 1u << binding;
    }
}

void GpuCommands::_bindStorage(const uint64_t bufferId, const VkBuffer storage, const uint64_t newId) {
    // A buffer without storage was bound as nothing: no binding is its own.
    if (bufferId == 0) {
        return;
    }
    for (uint32_t binding{0}; binding < FirstSamplerBinding; ++binding) {
        if (_bindings[binding].BufferId == bufferId) {
            _bindings[binding].Buffer = storage;
            _bindings[binding].BufferId = newId;
            for (auto& dirty : _dirtyBindings) {
                dirty |= 1u << binding;
            }
        }
    }
    for (auto& vertexBuffer : _vertexBuffers) {
        if (vertexBuffer.BufferId == bufferId) {
            vertexBuffer.Buffer = storage;
            vertexBuffer.BufferId = newId;
            _areVertexBuffersPushed = false;
        }
    }
    if (_indexBuffer.BufferId == bufferId) {
        _indexBuffer = {.Buffer = storage, .BufferId = newId};
        _isIndexBufferPushed = false;
    }
}

GpuCommands::Binding GpuCommands::_placeholderOf(const uint32_t binding) const {
    const bool isDepth{KindOf(binding) == GpuBindingKind::DepthSampler};
    const GpuPlaceholderImage& image{_placeholders.GetImage(isDepth)};
    return {.Image = image.Image, .View = image.View, .Sampler = image.Sampler, .Aspect = image.Aspect, .Layout = ReadLayoutOf(isDepth)};
}

bool GpuCommands::_isInTarget(const VkImage image) const {
    return std::ranges::any_of(std::span{_target.Colors}.first(_target.ColorCount), [image](const TargetImage& target) { return target.Image == image; }) ||
           (_target.HasDepth && _target.Depth.Image == image);
}

void GpuCommands::_beforeAccess(const bool writes) {
    if (!_hasPendingWrites && !(writes && _hasPendingReads)) {
        return;
    }
    VkPipelineStageFlags2 sourceStages{0};
    VkAccessFlags2 sourceAccesses{0};
    if (_hasPendingWrites) {
        sourceStages |= VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT | VK_PIPELINE_STAGE_2_TRANSFER_BIT;
        sourceAccesses |= BufferWrites;
    }
    if (_hasPendingReads) {
        // What read it, which a write must not overtake: shaders, the draws, and the copies that take its bytes.
        sourceStages |= VK_PIPELINE_STAGE_2_VERTEX_INPUT_BIT | VK_PIPELINE_STAGE_2_VERTEX_SHADER_BIT | VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT |
                        VK_PIPELINE_STAGE_2_DRAW_INDIRECT_BIT | VK_PIPELINE_STAGE_2_TRANSFER_BIT;
        sourceAccesses |= BufferReads & ~VK_ACCESS_2_TRANSFER_READ_BIT;
    }
    const VkMemoryBarrier2 barrier{
        .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER_2,
        .srcStageMask = sourceStages,
        .srcAccessMask = sourceAccesses,
        .dstStageMask = BufferStages,
        .dstAccessMask = BufferReads | BufferWrites,
    };
    const VkDependencyInfo dependency{.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO, .memoryBarrierCount = 1, .pMemoryBarriers = &barrier};
    vkCmdPipelineBarrier2(_commandBuffer, &dependency);
    ++_statistics.BufferBarriers;
    _hasPendingWrites = false;
    _hasPendingReads = false;
}

void GpuCommands::_prepareToRun(const VkPipelineBindPoint bindPoint) {
    const std::size_t index{BindPointIndex(bindPoint)};
    if (_boundPipelines[index] != _pipelines[index]) {
        vkCmdBindPipeline(_commandBuffer, bindPoint, _pipelines[index]);
        _boundPipelines[index] = _pipelines[index];
    }
    if (!_arePushConstantsPushed && _pushConstantBytes > 0) {
        vkCmdPushConstants(_commandBuffer, _device.GetPipelineLayout(), AllShaderStages, 0, static_cast<uint32_t>(_pushConstantBytes), _pushConstants.data());
        _arePushConstantsPushed = true;
    }
    _pushDescriptors(bindPoint);
}

void GpuCommands::_pushDescriptors(const VkPipelineBindPoint bindPoint) {
    uint32_t& dirty{_dirtyBindings[BindPointIndex(bindPoint)]};
    if (dirty == 0) {
        return;
    }
    std::array<VkDescriptorBufferInfo, BindingCount> bufferInfos{};
    std::array<VkDescriptorImageInfo, BindingCount> imageInfos{};
    std::array<VkWriteDescriptorSet, BindingCount> writes{};
    uint32_t count{0};
    for (uint32_t binding{0}; binding < BindingCount; ++binding) {
        if ((dirty & (1u << binding)) == 0) {
            continue;
        }
        const Binding& bound{_bindings[binding]};
        VkWriteDescriptorSet& write{writes[count]};
        write = {.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
                 .dstBinding = binding,
                 .descriptorCount = 1,
                 .descriptorType = VE::Vulkan::DescriptorTypeOf(binding)};
        if (VE::Bindings::IsSampler(binding)) {
            imageInfos[count] = {.sampler = bound.Sampler, .imageView = bound.View, .imageLayout = bound.Layout};
            write.pImageInfo = &imageInfos[count];
        } else {
            bufferInfos[count] = {.buffer = bound.Buffer, .offset = bound.Offset, .range = bound.Range};
            write.pBufferInfo = &bufferInfos[count];
        }
        ++count;
    }
    _device.GetPushDescriptorFunction()(_commandBuffer, bindPoint, _device.GetPipelineLayout(), 0, count, writes.data());
    dirty = 0;
}

void GpuCommands::_prepareToDraw() {
    assert((_target.ColorCount > 0 || _target.HasDepth) && _pipelines[BindPointIndex(VK_PIPELINE_BIND_POINT_GRAPHICS)] != VK_NULL_HANDLE);

    // What the shaders sample is in the layout for it, which is not changed inside the scope of a render target. An image that is drawn
    // on stays as the target needs it: a pipeline does not sample what it draws on, even when a number is still bound to it.
    for (uint32_t binding{FirstSamplerBinding}; binding < BindingCount; ++binding) {
        const Binding& bound{_bindings[binding]};
        if (_layouts.Get(bound.Image) != bound.Layout && !_isInTarget(bound.Image)) {
            _endRendering();
            _transitionImage(bound.Image, bound.Aspect, bound.Levels, bound.Layout);
        }
    }
    // The same for the buffers: a draw reads what was written before it, and the barrier is outside of the scope too.
    if (_hasPendingWrites) {
        _endRendering();
        _beforeAccess(false);
    }
    if (!_isRendering) {
        _beginRendering();
    }

    _prepareToRun(VK_PIPELINE_BIND_POINT_GRAPHICS);

    const VkExtent2D targetSize{_target.ColorCount > 0 ? VkExtent2D{_target.Colors[0].Width, _target.Colors[0].Height}
                                                        : VkExtent2D{_target.Depth.Width, _target.Depth.Height}};
    if (!_isViewportPushed) {
        const VkRect2D area{_viewport.value_or(VkRect2D{.offset = {0, 0}, .extent = targetSize})};
        // A negative height flips y: clip space has y up as in OpenGL, which also has the origin of the viewport in the lower left corner.
        const VkViewport viewport{.x = static_cast<float>(area.offset.x),
                                  .y = static_cast<float>(static_cast<int32_t>(targetSize.height) - area.offset.y),
                                  .width = static_cast<float>(area.extent.width),
                                  .height = -static_cast<float>(area.extent.height),
                                  .minDepth = 0.f,
                                  .maxDepth = 1.f};
        const VkRect2D scissor{.offset = {area.offset.x, static_cast<int32_t>(targetSize.height) - area.offset.y - static_cast<int32_t>(area.extent.height)},
                               .extent = area.extent};
        vkCmdSetViewport(_commandBuffer, 0, 1, &viewport);
        vkCmdSetScissor(_commandBuffer, 0, 1, &scissor);
        _isViewportPushed = true;
    }
    if (!_isCullPushed) {
        vkCmdSetCullMode(_commandBuffer, _cullsBackFaces ? VK_CULL_MODE_BACK_BIT : VK_CULL_MODE_NONE);
        _isCullPushed = true;
    }
    if (!_areVertexBuffersPushed) {
        std::array<VkBuffer, VE::Gpu::MaxVertexBuffers> buffers{};
        std::array<VkDeviceSize, VE::Gpu::MaxVertexBuffers> offsets{};
        for (auto binding{0uz}; binding < buffers.size(); ++binding) {
            buffers[binding] = _vertexBuffers[binding].Buffer != VK_NULL_HANDLE ? _vertexBuffers[binding].Buffer : _placeholders.GetBuffer();
            offsets[binding] = _vertexBuffers[binding].Offset;
        }
        vkCmdBindVertexBuffers(_commandBuffer, 0, static_cast<uint32_t>(buffers.size()), buffers.data(), offsets.data());
        _areVertexBuffersPushed = true;
    }
    if (!_isIndexBufferPushed) {
        vkCmdBindIndexBuffer(_commandBuffer, _indexBuffer.Buffer != VK_NULL_HANDLE ? _indexBuffer.Buffer : _placeholders.GetBuffer(), 0, VK_INDEX_TYPE_UINT32);
        _isIndexBufferPushed = true;
    }
    _hasPendingReads = true;
}

void GpuCommands::_beginRendering() {
    assert(_target.ColorCount > 0 || _target.HasDepth);
    const VkCommandBuffer commandBuffer{_getCommandBuffer()};
    const std::optional<GpuClear> clear{std::exchange(_pendingClear, std::nullopt)};
    for (const TargetImage& color : std::span{_target.Colors}.first(_target.ColorCount)) {
        _transitionImage(color.Image, color.Aspect, 1, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
    }
    if (_target.HasDepth) {
        _transitionImage(_target.Depth.Image, _target.Depth.Aspect, 1, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL);
    }

    std::array<VkRenderingAttachmentInfo, 4> colorInfos{};
    for (auto index{0uz}; index < _target.ColorCount; ++index) {
        const bool isCleared{clear && clear->Color.has_value()};
        colorInfos[index] = {
            .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
            .imageView = _target.Colors[index].View,
            .imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
            .loadOp = isCleared ? VK_ATTACHMENT_LOAD_OP_CLEAR : VK_ATTACHMENT_LOAD_OP_LOAD,
            .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
            .clearValue = {.color = isCleared ? ClearColorOf(*clear->Color, _target.Colors[index].IsUnsignedInteger) : VkClearColorValue{}},
        };
    }
    const bool isDepthCleared{clear && clear->Depth.has_value()};
    const VkRenderingAttachmentInfo depthInfo{
        .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
        .imageView = _target.Depth.View,
        .imageLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL,
        .loadOp = isDepthCleared ? VK_ATTACHMENT_LOAD_OP_CLEAR : VK_ATTACHMENT_LOAD_OP_LOAD,
        .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
        .clearValue = {.depthStencil = {.depth = isDepthCleared ? *clear->Depth : 1.f}},
    };
    const VkExtent2D size{_target.ColorCount > 0 ? VkExtent2D{_target.Colors[0].Width, _target.Colors[0].Height}
                                                  : VkExtent2D{_target.Depth.Width, _target.Depth.Height}};
    const VkRenderingInfo renderingInfo{
        .sType = VK_STRUCTURE_TYPE_RENDERING_INFO,
        .renderArea = {.offset = {0, 0}, .extent = size},
        .layerCount = 1,
        .colorAttachmentCount = _target.ColorCount,
        .pColorAttachments = colorInfos.data(),
        .pDepthAttachment = _target.HasDepth ? &depthInfo : nullptr,
    };
    vkCmdBeginRendering(commandBuffer, &renderingInfo);
    ++_statistics.RenderScopes;
    _isRendering = true;
}

void GpuCommands::_endRendering() {
    if (!_isRendering) {
        return;
    }
    vkCmdEndRendering(_commandBuffer);
    _isRendering = false;
    // What was drawn on can be read by the shaders: the next one that does needs no change of layout.
    for (const TargetImage& color : std::span{_target.Colors}.first(_target.ColorCount)) {
        if (color.IsSampled) {
            _transitionImage(color.Image, color.Aspect, 1, ReadLayoutOf(false));
        }
    }
    if (_target.HasDepth && _target.Depth.IsSampled) {
        _transitionImage(_target.Depth.Image, _target.Depth.Aspect, 1, ReadLayoutOf(true));
    }
}

void GpuCommands::_flushClear() {
    if (_pendingClear) {
        _beginRendering();
        _endRendering();
    }
}

void GpuCommands::_flushClearOf(const VkImage image) {
    if (_pendingClear && _isInTarget(image)) {
        _flushClear();
    }
}

void GpuCommands::_transition(const GpuImage& image, const VkImageLayout layout) {
    _transitionImage(image.GetHandle(), image.GetAspect(), image.GetMipLevels(), layout);
}

void GpuCommands::_transitionImage(const VkImage image, const VkImageAspectFlags aspect, const uint32_t levels, const VkImageLayout layout) {
    if (_layouts.Transition(_getCommandBuffer(), image, aspect, levels, layout)) {
        ++_statistics.ImageTransitions;
    }
}

GpuStagingSpace GpuCommands::_allocateStaging(const std::size_t bytes) {
    // A load reads more than the memory should hold at once: what was recorded is sent and waited for, and its chunks are used again.
    if (const std::size_t pending{_staging.GetPendingBytes()}; pending > 0 && pending + bytes > VE::Gpu::MaxPendingStagingBytes) {
        _device.FlushAndWait();
    }
    return _staging.Allocate(bytes);
}

void GpuCommands::_makeReadableByHost() {
    constexpr VkMemoryBarrier2 barrier{
        .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER_2,
        .srcStageMask = VK_PIPELINE_STAGE_2_TRANSFER_BIT,
        .srcAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT,
        .dstStageMask = VK_PIPELINE_STAGE_2_HOST_BIT,
        .dstAccessMask = VK_ACCESS_2_HOST_READ_BIT,
    };
    const VkDependencyInfo dependency{.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO, .memoryBarrierCount = 1, .pMemoryBarriers = &barrier};
    vkCmdPipelineBarrier2(_commandBuffer, &dependency);
}

void GpuCommands::_finishRead(const std::span<std::byte> bytes) {
    _device.FlushAndWait();
    _readback.Read(bytes);
}

void GpuCommands::_sendPushConstants(const std::span<const std::byte> bytes) {
    assert(bytes.size() % 4 == 0 && bytes.size() <= VE::PushConstants::MaxBytes);
    std::ranges::copy(bytes, _pushConstants.begin());
    _pushConstantBytes = bytes.size();
    _arePushConstantsPushed = false;
}

#pragma endregion
