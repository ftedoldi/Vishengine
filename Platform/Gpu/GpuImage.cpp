#include "GpuImage.h"

#include "Platform/Gpu/GpuCommands.h"
#include "Platform/Gpu/GpuDevice.h"

#include <utility>

GpuImage::GpuImage(GpuDevice& device, const GpuImageSpec& spec) : GpuImage{device, spec, VE::Vulkan::MakeImage(device.GetAllocator(), spec)} {}

GpuImage::GpuImage(GpuDevice& device, const GpuImageSpec& spec, VE::Vulkan::UniqueImage image)
    : _device{&device},
      _id{device.MakeId()},
      _spec{spec},
      _image{std::move(image)},
      _view{VE::Vulkan::MakeImageView(device.GetDevice(), _image.get(), spec.Format, spec.MipLevels)} {}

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
      _view{std::move(other._view)} {}

GpuImage& GpuImage::operator=(GpuImage&& other) noexcept {
    if (this != &other) {
        _release();
        _device = std::exchange(other._device, nullptr);
        _id = std::exchange(other._id, 0);
        _spec = other._spec;
        _image = std::move(other._image);
        _view = std::move(other._view);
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

GpuFormat GpuImage::GetFormat() const {
    return _spec.Format;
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
    _device->KeepUntilDone(std::move(_image));
    _device = nullptr;
    _id = 0;
}
