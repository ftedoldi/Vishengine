#include "Paths.h"

#if defined(_WIN32)
    #ifndef WIN32_LEAN_AND_MEAN
        #define WIN32_LEAN_AND_MEAN
    #endif
    #ifndef NOMINMAX
        #define NOMINMAX
    #endif
    #include <windows.h>
#elif defined(__APPLE__)
    #include <mach-o/dyld.h>
    #include <cstdint>
    #include <vector>
#endif

#include <algorithm>
#include <system_error>

namespace Paths {

#pragma region Directories

std::filesystem::path GetExecutableDirectory() {
#if defined(_WIN32)
    std::wstring buffer(MAX_PATH, L'\0');
    while (true) {
        const auto length{GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()))};
        if (length == 0) {
            break;
        }
        if (length < buffer.size()) {
            buffer.resize(length);
            return std::filesystem::path{buffer}.parent_path();
        }
        buffer.resize(buffer.size() * 2);
    }
#elif defined(__APPLE__)
    uint32_t size{0};
    _NSGetExecutablePath(nullptr, &size);
    std::vector<char> buffer(size);
    if (_NSGetExecutablePath(buffer.data(), &size) == 0) {
        std::error_code error{};
        const auto canonicalPath{std::filesystem::weakly_canonical(buffer.data(), error)};
        return (error ? std::filesystem::path{buffer.data()} : canonicalPath).parent_path();
    }
#else
    std::error_code error{};
    const auto executablePath{std::filesystem::read_symlink("/proc/self/exe", error)};
    if (!error) {
        return executablePath.parent_path();
    }
#endif
    return std::filesystem::current_path();
}

const std::filesystem::path& GetResourceRoot() {
    static const std::filesystem::path resourceRoot{[] {
        auto executableDirectory{GetExecutableDirectory()};
        if (std::error_code error{}; std::filesystem::is_directory(executableDirectory / "Assets", error)) {
            return executableDirectory;
        }
        return std::filesystem::path{PROJECT_SOURCE_DIR};
    }()};
    return resourceRoot;
}

std::filesystem::path GetShadersDirectory() {
    return std::filesystem::path{PROJECT_SOURCE_DIR} / "Shaders" / "GlslShaders";
}

std::filesystem::path GetSpirvDirectory() {
    auto copiedDirectory{GetExecutableDirectory() / "Spirv"};
    if (std::error_code error{}; std::filesystem::is_directory(copiedDirectory, error)) {
        return copiedDirectory;
    }
    return std::filesystem::path{VISHENGINE_SPIRV_DIRECTORY};
}

std::filesystem::path GetAssetsDirectory() {
    return GetResourceRoot() / "Assets";
}

std::filesystem::path GetFontsDirectory() {
    auto copiedFontsDirectory{GetResourceRoot() / "Fonts"};
    if (std::error_code error{}; std::filesystem::is_directory(copiedFontsDirectory, error)) {
        return copiedFontsDirectory;
    }
    return std::filesystem::path{PROJECT_SOURCE_DIR} / "Libs" / "imgui" / "misc" / "fonts";
}

#pragma endregion

#pragma region Conversions

// On Windows path::string() is in another encoding, and may throw.
std::string ToUtf8(const std::filesystem::path& path) {
    try {
        const auto text{path.u8string()};
        return {text.begin(), text.end()};
    } catch (const std::system_error&) {
        // Windows allows names that are not valid Unicode (unpaired surrogates).
        std::string text{};
        for (const auto character : path.native()) {
            text.push_back(character > 0 && character < 128 ? static_cast<char>(character) : '?');
        }
        return text;
    }
}

std::filesystem::path FromUtf8(const std::string_view text) {
    return std::filesystem::path{std::u8string{text.begin(), text.end()}};
}

std::string NameAsset(const std::filesystem::path& path) {
    std::error_code error{};
    const auto fromAssets{std::filesystem::relative(path, GetAssetsDirectory(), error)};
    const bool isInAssets{!error && !fromAssets.empty() && *fromAssets.begin() != ".."};
    auto name{ToUtf8(isInAssets ? fromAssets : std::filesystem::absolute(path, error))};
    std::ranges::replace(name, static_cast<char>(std::filesystem::path::preferred_separator), '/');
    return name;
}

std::filesystem::path FindAsset(const std::string_view name) {
    // The whole path stays as it is.
    return GetAssetsDirectory() / FromUtf8(name);
}

#pragma endregion

}
