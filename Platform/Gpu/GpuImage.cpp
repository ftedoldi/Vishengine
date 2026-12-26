#include "GpuImage.h"

#include "Platform/Gpu/GpuCommands.h"

#include <cassert>
#include <utility>

namespace {

std::vector<VE::Vulkan::Unique<VkImageView>> MakeLevelViews(const VkDevice device, const VkImage image, const GpuImageSpec& spec) {
    std::vector<VE::Vulkan::Unique<VkImageView>> views{};
    if (VE::HasAny(spec.Usage, GpuImageUsage::Storage)) {
        for (uint32_t level{0}; level < spec.MipLevels; ++level) {
            views.push_back(VE::Vulkan::MakeImageView(device, image, spec, 1, level));
        }
    }
    return views;
}

}

GpuImage::GpuImage(GpuDevice& device, const GpuImageSpec& spec) : GpuImage{device, spec, VE::Vulkan::MakeImage(device.GetAllocator(), spec)} {}

GpuImage::GpuImage(GpuDevice& device, const GpuImageSpec& spec, VE::Vulkan::UniqueImage image)
    : _device{&device},
      _id{device.MakeId()},
      _spec{spec},
      _image{std::move(image)},
      _view{VE::Vulkan::MakeImageView(device.GetDevice(), _image.get(), spec, spec.MipLevels)},
      _levelViews{MakeLevelViews(device.GetDevice(), _image.get(), spec)} {}

GpuImage GpuImage::Wrap(GpuDevice& device, const VkImage image, const GpuImageSpec& spec) {
    // Without the allocator: the owner of the image destroys it.
    return GpuImage{device, spec, VE::Vulkan::UniqueImage{image}};
}

GpuImage::~GpuImage() {
    _release();
}

GpuImage::GpuImage(GpuImage&& other) noexcept
    : _device{std::exchange(other._device, nullptr)},
      _id{std::exchange(other._id, 0)},
      _spec{other._spec},
      _image{std::move(other._image)},
      _view{std::move(other._view)},
      _levelViews{std::move(other._levelViews)} {}

GpuImage& GpuImage::operator=(GpuImage&& other) noexcept {
    if (this != &other) {
        _release();
        _device = std::exchange(other._device, nullptr);
        _id = std::exchange(other._id, 0);
        _spec = other._spec;
        _image = std::move(other._image);
        _view = std::move(other._view);
        _levelViews = std::move(other._levelViews);
    }
    return *this;
}

#pragma region Getters

uint64_t GpuImage::GetId() const {
    return _id;
}

VkImage GpuImage::GetHandle() const {
    return _image.get();
}

VkImageView GpuImage::GetView() const {
    return _view.get();
}

VkImageView GpuImage::GetLevelView(const uint32_t level) const {
    assert(level < _levelViews.size() && "only an image that shaders write has a view of each level");
    return _levelViews[level].get();
}

GpuFormat GpuImage::GetFormat() const {
    return _spec.Format;
}

GpuImageUsage GpuImage::GetUsage() const {
    return _spec.Usage;
}

uint32_t GpuImage::GetLayers() const {
    return VE::Vulkan::LayersOf(_spec);
}

uint32_t GpuImage::GetWidth() const {
    return _spec.Width;
}

uint32_t GpuImage::GetHeight() const {
    return _spec.Height;
}

uint32_t GpuImage::GetMipLevels() const {
    return _spec.MipLevels;
}

uint32_t GpuImage::GetSamples() const {
    return _spec.Samples;
}

bool GpuImage::IsDepth() const {
    return VE::Formats::IsDepth(_spec.Format);
}

bool GpuImage::IsSampled() const {
    return VE::HasAny(_spec.Usage, GpuImageUsage::Sampled);
}

bool GpuImage::IsEmpty() const {
    return _image == nullptr;
}

#pragma endregion

void GpuImage::_release() {
    if (_device == nullptr) {
        return;
    }
    // Nothing is bound to it any more, and its layout is not known any more.
    auto& commands{_device->GetCommands()};
    commands.Unbind(*this);
    commands.Discard(*this);
    _device->KeepUntilDone(std::move(_view));
    for (auto& view : _levelViews) {
        _device->KeepUntilDone(std::move(view));
    }
    _levelViews.clear();
    _device->KeepUntilDone(std::move(_image));
    _device = nullptr;
    _id = 0;
}
