#include "GpuImageRef.h"

#include "Platform/Gpu/VulkanTypes.h"

GpuImageRef VE::Gpu::RefTo(const GpuImage& image) {
    return {.Handle = image.GetHandle(),
            .View = image.GetView(),
            .Format = image.GetFormat(),
            .MipLevels = image.GetMipLevels(),
            .Layers = image.GetLayers(),
            .Usage = image.GetUsage()};
}

VkImageLayout VE::Gpu::ReadLayoutOf(const GpuImageRef& image) {
    return Vulkan::ReadLayoutOf(image.Format, image.Usage);
}
