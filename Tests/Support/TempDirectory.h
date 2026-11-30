#pragma once

#include <atomic>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>

// A directory that is deleted, with everything in it, at the end of the test.
class TempDirectory {
public:
    TempDirectory() {
        static std::atomic<int> counter{0};
        const auto timestamp{std::chrono::steady_clock::now().time_since_epoch().count()};
        _path = std::filesystem::temp_directory_path() /
                ("vishengine_test_" + std::to_string(timestamp) + "_" + std::to_string(counter++));
        std::filesystem::create_directories(_path);
    }

    ~TempDirectory() {
        std::error_code error{};
        std::filesystem::remove_all(_path, error);
    }

    TempDirectory(const TempDirectory&) = delete;
    TempDirectory& operator=(const TempDirectory&) = delete;

    [[nodiscard]] const std::filesystem::path& Path() const { return _path; }

    std::filesystem::path Write(const std::filesystem::path& relativePath, const std::string_view content) const {
        auto path{(_path / relativePath).make_preferred()};
        std::filesystem::create_directories(path.parent_path());
        std::ofstream{path, std::ios::binary}.write(content.data(), static_cast<std::streamsize>(content.size()));
        return path;
    }

    std::filesystem::path MakeDirectory(const std::filesystem::path& relativePath) const {
        auto path{(_path / relativePath).make_preferred()};
        std::filesystem::create_directories(path);
        return path;
    }

private:
    std::filesystem::path _path{};
};
