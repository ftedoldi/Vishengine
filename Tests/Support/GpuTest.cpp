#include "GpuTest.h"

#include "Core/Log.h"
#include "Platform/Gpu/GpuCommands.h"
#include "Platform/Gpu/GpuPipeline.h"
#include "Platform/Gpu/GpuSampler.h"
#include "Platform/Paths.h"
#include "Shaders/GlslShaders/Common/Bindings.h"

#include <algorithm>
#include <cstdlib>
#include <memory>
#include <ostream>
#include <string_view>

namespace {

// The block PushConstants of CopyLevel.comp.
struct LevelConstants {
    int32_t Level{};
};

bool IsGpuRequired() {
    const char* const value{std::getenv("VISHENGINE_REQUIRE_GPU")};
    return value != nullptr && std::string_view{value} == "1";
}

// Made by the first test that asks, and kept: a device takes some time to make. Null when there is none.
GpuDevice* SharedDevice() {
    static const std::unique_ptr<GpuDevice> device{[]() -> std::unique_ptr<GpuDevice> {
        try {
            auto made{std::make_unique<GpuDevice>()};
            // What the loader said when it started is not the test's.
            Log::Clear();
            return made;
        } catch (const std::exception& exception) {
            Log::Error("{}", exception.what());
            return nullptr;
        }
    }()};
    return device.get();
}

}

void GpuTest::SetUp() {
    if (SharedDevice() == nullptr) {
        if (IsGpuRequired()) {
            FAIL() << "A GPU that can run the engine could not be used";
        }
        GTEST_SKIP() << "A GPU that can run the engine could not be used";
    }
    Log::Clear();
}

void GpuTest::TearDown() {
    if (!HasGpu()) {
        return;
    }
    Device().FlushAndWait();
    // What the validation layer said, which the device logs: the other messages are the ones that a test expects, and looks for.
    const auto entries{Log::GetEntries()};
    for (const auto& entry : entries.Entries()) {
        if (entry.Level != LogLevel::Info && entry.Message.starts_with("Vulkan")) {
            ADD_FAILURE() << "Logged: " << entry.Message;
        }
    }
}

bool GpuTest::HasGpu() {
    return SharedDevice() != nullptr;
}

GpuDevice& GpuTest::Device() {
    return *SharedDevice();
}

std::filesystem::path GpuTest::ShaderFile(const std::string_view name) {
    return Paths::GetExecutableDirectory() / "TestSpirv" / name;
}

std::vector<uint32_t> GpuTest::ReadWords(const GpuBuffer& buffer, const std::size_t count) {
    std::vector<uint32_t> words(count);
    Device().GetCommands().Read(buffer, 0, std::as_writable_bytes(std::span{words}));
    return words;
}

GpuBuffer GpuTest::MakeWords(const std::span<const uint32_t> words) {
    GpuBuffer buffer{Device(), GpuBufferUsage::Storage};
    buffer.SetData(words);
    return buffer;
}

std::vector<Texel> GpuTest::ReadTexels(const GpuImage& image, GpuDevice& device) {
    std::vector<Texel> texels(static_cast<std::size_t>(image.GetWidth()) * image.GetHeight());
    device.GetCommands().ReadImage(image, 0, 0, image.GetWidth(), image.GetHeight(), std::as_writable_bytes(std::span{texels}));
    return texels;
}

PixelImage GpuTest::ReadPixelsFromTop(const GpuImage& image, GpuDevice& device) {
    PixelImage pixels{.Width = static_cast<int>(image.GetWidth()), .Height = static_cast<int>(image.GetHeight())};
    const auto texels{ReadTexels(image, device)};
    pixels.Pixels.reserve(texels.size());
    for (const auto& texel : texels) {
        pixels.Pixels.push_back({texel[0], texel[1], texel[2], texel[3]});
    }
    return pixels;
}

PixelImage GpuTest::ReadPixels(const GpuImage& image, GpuDevice& device) {
    const auto fromTop{ReadPixelsFromTop(image, device)};
    PixelImage pixels{.Width = fromTop.Width, .Height = fromTop.Height};
    pixels.Pixels.reserve(fromTop.Pixels.size());
    for (auto row{pixels.Height}; row-- > 0;) {
        const auto first{fromTop.Pixels.begin() + static_cast<std::ptrdiff_t>(row) * pixels.Width};
        pixels.Pixels.insert(pixels.Pixels.end(), first, first + pixels.Width);
    }
    return pixels;
}

std::vector<float> GpuTest::ReadDepths(const GpuImage& image) {
    std::vector<float> depths(static_cast<std::size_t>(image.GetWidth()) * image.GetHeight());
    Device().GetCommands().ReadImage(image, 0, 0, image.GetWidth(), image.GetHeight(), std::as_writable_bytes(std::span{depths}));
    return depths;
}

std::vector<float> GpuTest::ReadLevel(const GpuImage& image, const uint32_t level) {
    const auto width{std::max(1u, image.GetWidth() >> level)};
    const auto height{std::max(1u, image.GetHeight() >> level)};
    const GpuBuffer copy{Device(), GpuBufferUsage::Storage, std::size_t{width} * height * sizeof(float)};
    auto pipeline{GpuPipeline::Compute(Device(), ShaderFile("CopyLevel.comp.spv"))};
    auto& commands{Device().GetCommands()};
    commands.Use(pipeline);
    commands.BindTexture(VE::Bindings::TextureDiffuseBinding, image, Device().GetSampler({.MinFilter = TextureFilter::Nearest, .MagFilter = TextureFilter::Nearest}));
    commands.BindStorageBuffer(0, copy);
    commands.SetPushConstants(LevelConstants{.Level = static_cast<int32_t>(level)});
    commands.Dispatch(width, height);
    commands.UnbindTexture(VE::Bindings::TextureDiffuseBinding);
    std::vector<float> texels(std::size_t{width} * height);
    copy.Read(0, texels);
    return texels;
}

void PrintTo(const Pixel& pixel, std::ostream* const os) {
    *os << "rgba(" << +pixel.R << ", " << +pixel.G << ", " << +pixel.B << ", " << +pixel.A << ")";
}

const Pixel& PixelImage::At(const int x, const int y) const {
    return Pixels.at(static_cast<std::size_t>(y) * Width + x);
}

const Pixel& PixelImage::Center() const {
    return At(Width / 2, Height / 2);
}
