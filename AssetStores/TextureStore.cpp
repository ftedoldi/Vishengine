#include "TextureStore.h"

#include "Core/Log.h"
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

// The same image is another texture when its texels are read in another way.
std::string MakeKey(const std::string& imageKey, const TextureContent content) {
    return std::format("{}|{}", imageKey, std::to_underlying(content));
}

}

TextureStore::TextureStore(GpuDevice& device) : _device{device} {}

#pragma region Loading

Handle<Texture> TextureStore::Load(const std::filesystem::path& path, const TextureContent content) {
    return _load(MakeKey(MakeFileKey(path), content), [this, &path, content] { return Texture::FromFile(_device, path, content); });
}

Handle<Texture> TextureStore::LoadEmbedded(const std::filesystem::path& modelPath, const std::string_view name, const aiTexture* const texture,
                                           const TextureContent content) {
    return _load(MakeKey(std::format("{}|{}", MakeFileKey(modelPath), name), content),
                 [this, texture, content] { return Texture::FromEmbedded(_device, texture, content); });
}

#pragma endregion

#pragma region Getters

const Texture* TextureStore::Get(const Handle<Texture> handle) const {
    return _textures.Get(handle);
}

std::size_t TextureStore::GetCount() const {
    return _textures.GetCount();
}

#pragma endregion

#pragma region References

void TextureStore::AddReference(const Handle<Texture> handle) {
    _textures.AddReference(handle);
}

void TextureStore::Release(const Handle<Texture> handle) {
    if (_textures.RemoveReference(handle)) {
        _textures.Remove(handle);
        std::erase_if(_handlesByKey, [handle](const auto& entry) { return entry.second == handle; });
    }
}

#pragma endregion

template<std::invocable LoadTexture>
Handle<Texture> TextureStore::_load(std::string key, const LoadTexture& loadTexture) {
    if (const auto it{_handlesByKey.find(key)}; it != _handlesByKey.end()) {
        return it->second;
    }
    auto texture{loadTexture()};
    if (!texture) {
        Log::Error("{}", texture.error());
    }
    // Also when it cannot be loaded, with an empty texture: it is reported only once.
    const auto handle{_textures.Add(std::move(texture).value_or(Texture{}))};
    _handlesByKey.emplace(std::move(key), handle);
    return handle;
}
