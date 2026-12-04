#include "TempDirectory.h"

#include <atomic>
#include <chrono>
#include <fstream>
#include <string>

TempDirectory::TempDirectory() {
    static std::atomic<int> counter{0};
    const auto timestamp{std::chrono::steady_clock::now().time_since_epoch().count()};
    _path = std::filesystem::temp_directory_path() /
            ("vishengine_test_" + std::to_string(timestamp) + "_" + std::to_string(counter++));
    std::filesystem::create_directories(_path);
}

TempDirectory::~TempDirectory() {
    std::error_code error{};
    std::filesystem::remove_all(_path, error);
}

const std::filesystem::path& TempDirectory::Path() const {
    return _path;
}

#pragma region Files

std::filesystem::path TempDirectory::Write(const std::filesystem::path& relativePath, const std::string_view content) const {
    auto path{(_path / relativePath).make_preferred()};
    std::filesystem::create_directories(path.parent_path());
    std::ofstream{path, std::ios::binary}.write(content.data(), static_cast<std::streamsize>(content.size()));
    return path;
}

std::filesystem::path TempDirectory::MakeDirectory(const std::filesystem::path& relativePath) const {
    auto path{(_path / relativePath).make_preferred()};
    std::filesystem::create_directories(path);
    return path;
}

#pragma endregion
