#include "GpuImageRef.h"

#include "Platform/Gpu/GpuImage.h"

GpuImageRef VE::Gpu::RefTo(const GpuImage& image) {
    return {.Handle = image.GetHandle(), .View = image.GetView(), .Format = image.GetFormat(), .MipLevels = image.GetMipLevels()};
}
