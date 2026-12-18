#include "GpuTest.h"

#include "Core/Log.h"
#include "Platform/GpuBuffer.h"
#include "Platform/GpuCommands.h"
#include "Platform/GpuImage.h"
#include "Platform/Paths.h"

#include <cstdlib>
#include <memory>
#include <string_view>

namespace {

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
    const auto entries{Log::GetEntries()};
    for (const auto& entry : entries.Entries()) {
        if (entry.Level != LogLevel::Info) {
            ADD_FAILURE() << "Logged: " << entry.Message;
        }
    }
}

bool GpuTest::HasGpu() const {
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

std::vector<Texel> GpuTest::ReadTexels(const GpuImage& image) {
    std::vector<Texel> texels(static_cast<std::size_t>(image.GetWidth()) * image.GetHeight());
    Device().GetCommands().ReadImage(image, 0, 0, image.GetWidth(), image.GetHeight(), std::as_writable_bytes(std::span{texels}));
    return texels;
}
