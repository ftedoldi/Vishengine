#pragma once

#include "SlotMap.h"
#include "Texture.h"

#include <ankerl/unordered_dense.h>

#include <concepts>
#include <cstddef>
#include <filesystem>
#include <string>
#include <string_view>

struct aiTexture;

// Owns the textures: each image is loaded once, whatever uses it and however many times it is imported.
class TextureStore {
public:
    // The texture of an image file. The same file gives the same texture, unless it changed in the meantime.
    Handle<Texture> Load(const std::filesystem::path& path);

    // The texture of an image that is inside a model file.
    Handle<Texture> LoadEmbedded(const std::filesystem::path& modelPath, std::string_view name, const aiTexture* texture);

    // Null if it has been released.
    [[nodiscard]] const Texture* Get(const Handle<Texture> handle) const { return _textures.Get(handle); }

    [[nodiscard]] std::size_t GetCount() const { return _textures.GetCount(); }

    // Called for the materials. A texture is released with its last reference; one that has never been referenced stays.
    void AddReference(const Handle<Texture> handle) { _textures.AddReference(handle); }

    void Release(Handle<Texture> handle);

private:
    // The texture of the key, loaded with loadTexture() if there is none yet. A failure is logged, and leaves an empty texture.
    template<std::invocable LoadTexture>
    Handle<Texture> _load(std::string key, const LoadTexture& loadTexture);

    SlotMap<Texture> _textures{};

    ankerl::unordered_dense::map<std::string, Handle<Texture>> _handlesByKey{};
};
