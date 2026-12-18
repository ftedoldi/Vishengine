#include "ShaderModule.h"

#include "Check.h"
#include "Platform/Paths.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <format>
#include <fstream>
#include <stdexcept>
#include <vector>

namespace {

std::vector<uint32_t> ReadSpirv(const std::filesystem::path& path) {
    std::ifstream stream{path, std::ios::binary | std::ios::ate};
    if (!stream) {
        throw std::runtime_error(std::format("Cannot open {}", Paths::ToUtf8(path)));
    }
    const auto bytes{static_cast<std::size_t>(stream.tellg())};
    if (bytes == 0 || bytes % sizeof(uint32_t) != 0) {
        throw std::runtime_error(std::format("{} is not SPIR-V: its size is not a number of 32-bit words", Paths::ToUtf8(path)));
    }
    std::vector<uint32_t> words(bytes / sizeof(uint32_t));
    stream.seekg(0);
    stream.read(reinterpret_cast<char*>(words.data()), static_cast<std::streamsize>(bytes));
    return words;
}

}

VkShaderModule CreateShaderModule(const VkDevice device, const std::string_view file) {
    const std::vector<uint32_t> code{ReadSpirv(Paths::GetExecutableDirectory() / "Shaders" / file)};
    const VkShaderModuleCreateInfo info{
        .sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
        .codeSize = code.size() * sizeof(uint32_t),
        .pCode = code.data(),
    };
    VkShaderModule module{};
    Check(vkCreateShaderModule(device, &info, nullptr, &module), "vkCreateShaderModule");
    return module;
}
