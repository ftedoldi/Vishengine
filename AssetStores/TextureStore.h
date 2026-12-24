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

/**
 * \brief Owns the textures: each image is loaded once, whatever uses it and however many times it is imported.
 */
class TextureStore {
public:
    /**
     * \brief Makes a store without textures.
     * \param device The GPU device. It outlives the store.
     */
    explicit TextureStore(GpuDevice& device);

#pragma region Loading

    /**
     * \brief Gives the texture of an image file. The same file gives the same texture, unless it changed in the
     *  meantime.
     * \param path The path to the file.
     * \param content What the texels hold.
     * \return The handle to the texture. When the file cannot be loaded, the texture is empty and the reason is in the
     *  log.
     */
    Handle<Texture> Load(const std::filesystem::path& path, TextureContent content = TextureContent::Color);

    /**
     * \brief Gives the texture of an image that is inside the file of a model. The same image gives the same texture,
     *  unless the file changed in the meantime.
     * \param modelPath The path to the file of the model.
     * \param name The name of the image, different from the others of the model.
     * \param texture The image, as Assimp gives it. It is not needed after the call.
     * \param content What the texels hold.
     * \return The handle to the texture. When the image cannot be loaded, the texture is empty and the reason is in
     *  the log.
     */
    Handle<Texture> LoadEmbedded(const std::filesystem::path& modelPath, std::string_view name, const aiTexture* texture,
                                 TextureContent content = TextureContent::Color);

#pragma endregion

#pragma region Getters

    /**
     * \brief Finds a texture.
     * \param handle The handle to the texture.
     * \return The texture, null if it has been released. Valid until a texture is added.
     */
    [[nodiscard]] const Texture* Get(Handle<Texture> handle) const;

    /**
     * \brief Tells how many textures there are.
     * \return The number of textures.
     */
    [[nodiscard]] std::size_t GetCount() const;

#pragma endregion

#pragma region References

    /**
     * \brief Counts one more reference to a texture. The materials do it by themselves. A texture that has never had
     *  one stays.
     * \param handle The handle to the texture. Nothing happens if it has been released.
     */
    void AddReference(Handle<Texture> handle);

    /**
     * \brief Counts one less reference to a texture, which goes with the last one.
     * \param handle The handle to the texture, given to AddReference() before. Nothing happens if it has been
     *  released.
     */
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
