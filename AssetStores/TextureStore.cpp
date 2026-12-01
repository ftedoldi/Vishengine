#include "TextureStore.h"

#include "Platform/Paths.h"

#include <format>
#include <system_error>
#include <utility>

namespace {

// Identifies the contents of a file: where it is, and when it was last changed.
std::string MakeFileKey(const std::filesystem::path& path) {
    std::error_code error{};
    auto canonicalPath{std::filesystem::weakly_canonical(path, error)};
    if (error) {
        canonicalPath = path;
    }
    const auto writeTime{std::filesystem::last_write_time(canonicalPath, error)};
    return std::format("{}|{}", Paths::ToUtf8(canonicalPath), error ? 0 : writeTime.time_since_epoch().count());
}

}

template<typename LoadTexture>
Handle<Texture> TextureStore::_load(const std::string& key, const LoadTexture& loadTexture) {
    if (const auto it{_handlesByKey.find(key)}; it != _handlesByKey.end()) {
        return it->second;
    }
    // Also when it cannot be loaded: it is reported only once.
    Texture texture{};
    loadTexture(texture);
    const auto handle{_textures.Add(std::move(texture))};
    _handlesByKey.emplace(key, handle);
    return handle;
}

Handle<Texture> TextureStore::Load(const std::filesystem::path& path) {
    return _load(MakeFileKey(path), [&path](Texture& texture) { texture.Create(path); });
}

Handle<Texture> TextureStore::LoadEmbedded(const std::filesystem::path& modelPath, const std::string& name, const aiTexture* const texture) {
    return _load(std::format("{}|{}", MakeFileKey(modelPath), name), [texture](Texture& newTexture) { newTexture.CreateEmbeddedTexture(texture); });
}

void TextureStore::Release(const Handle<Texture> handle) {
    if (_textures.RemoveReference(handle)) {
        _textures.Remove(handle);
        std::erase_if(_handlesByKey, [handle](const auto& entry) { return entry.second == handle; });
    }
}
