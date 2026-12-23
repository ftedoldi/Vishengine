#include "SceneFile.h"

#include "Core/Serialization/SceneReader.h"
#include "Core/Serialization/SceneWriter.h"

#include <fstream>
#include <iterator>
#include <string_view>
#include <system_error>
#include <utility>

namespace {

// False also when the disk is full: closing writes what is left.
bool WriteText(const std::filesystem::path& path, const std::string_view text) {
    std::ofstream file{path, std::ios::binary | std::ios::trunc};
    file.write(text.data(), static_cast<std::streamsize>(text.size()));
    file.close();
    return !file.fail();
}

}

namespace VE::Serialization {

bool IsSceneFile(const std::filesystem::path& path) {
    return path.extension() == SceneExtension;
}

std::expected<void, std::string> SaveScene(const entt::registry& registry, const std::filesystem::path& path) {
    const auto text{WriteScene(registry)};
    if (!text) {
        return std::unexpected{text.error()};
    }
    std::error_code error{};
    std::filesystem::create_directories(path.parent_path(), error);
    // Written aside, then put in its place: a program that dies halfway does not leave half a scene.
    auto newPath{path};
    newPath += ".new";
    if (!WriteText(newPath, *text)) {
        std::filesystem::remove(newPath, error);
        return std::unexpected{std::string{"the file cannot be written"}};
    }
    std::filesystem::rename(newPath, path, error);
    if (error) {
        const auto reason{error.message()};
        std::filesystem::remove(newPath, error);
        return std::unexpected{reason};
    }
    return {};
}

std::expected<std::vector<entt::entity>, std::string> LoadScene(entt::registry& registry, const std::filesystem::path& path) {
    std::ifstream file{path, std::ios::binary};
    if (!file) {
        return std::unexpected{std::string{"the file cannot be read"}};
    }
    return ReadScene(registry, std::string{std::istreambuf_iterator{file}, {}});
}

}
