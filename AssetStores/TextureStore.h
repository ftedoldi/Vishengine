#pragma once

#include "Handle.h"
#include "Platform/Gpu/GpuDevice.h"
#include "SlotMap.h"
#include "Texture.h"

#include <ankerl/unordered_dense.h>
#include <assimp/texture.h>

#include <concepts>
#include <cstddef>
#include <filesystem>
#include <string>
#include <string_view>

// Owns the textures: each image is loaded once, whatever uses it and however many times it is imported.
class TextureStore {
public:
    // The textures are made on the device, which outlives the store.
    explicit TextureStore(GpuDevice& device);

#pragma region Loading

    // The texture of an image file. The same file gives the same texture, unless it changed in the meantime.
    Handle<Texture> Load(const std::filesystem::path& path);

    // The texture of an image that is inside a model file.
    Handle<Texture> LoadEmbedded(const std::filesystem::path& modelPath, std::string_view name, const aiTexture* texture);

#pragma endregion

#pragma region Getters

    // Null if it has been released.
    [[nodiscard]] const Texture* Get(Handle<Texture> handle) const;

    [[nodiscard]] std::size_t GetCount() const;

#pragma endregion

#pragma region References

    // Called for the materials. A texture is released with its last reference; one that has never been referenced stays.
    void AddReference(Handle<Texture> handle);

    void Release(Handle<Texture> handle);

#pragma endregion

private:
    // The texture of the key, loaded with loadTexture() if there is none yet. A failure is logged, and leaves an empty texture.
    template<std::invocable LoadTexture>
    Handle<Texture> _load(std::string key, const LoadTexture& loadTexture);

    GpuDevice& _device;

    SlotMap<Texture> _textures{};

    ankerl::unordered_dense::map<std::string, Handle<Texture>> _handlesByKey{};
};
