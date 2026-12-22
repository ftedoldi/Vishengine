#pragma once

#include "AssetHolder.h"
#include "Components/Material.h"
#include "ComponentReferences.h"
#include "Handle.h"
#include "MaterialAsset.h"
#include "SlotMap.h"
#include "TextureStore.h"

#include <entt/entt.hpp>

#include <cstddef>
#include <cstdint>

/**
 * \brief Owns the materials. A material is released, along with the textures that nothing else uses, with the last
 *  Material component or HeldMaterial that refers to it. One that has never been used stays.
 */
class MaterialStore {
public:
    /**
     * \brief Makes a store without materials.
     * \param registry The registry of the scene. It outlives the store.
     * \param textures The store of the textures of the materials. It outlives this store.
     */
    MaterialStore(entt::registry& registry, TextureStore& textures);

#pragma region Materials

    /**
     * \brief Adds a material.
     * \param material The material to add.
     * \return The handle to the material.
     */
    Handle<MaterialAsset> Add(const MaterialAsset& material);

    /**
     * \brief Adds a material, unless there is already an identical one. It takes longer the more materials there are.
     * \param material The material to add.
     * \return The handle to the material, or to the one that is identical to it.
     */
    Handle<MaterialAsset> FindOrAdd(const MaterialAsset& material);

    /**
     * \brief Changes a material, for all the entities that use it.
     * \param handle The handle to the material. Nothing happens if it has been released.
     * \param material What the material becomes.
     */
    void Update(Handle<MaterialAsset> handle, const MaterialAsset& material);

#pragma endregion

#pragma region Getters

    /**
     * \brief Finds a material.
     * \param handle The handle to the material.
     * \return The material, null if it has been released. Valid until a material is added.
     */
    [[nodiscard]] const MaterialAsset* Get(Handle<MaterialAsset> handle) const;

    /**
     * \brief Tells how many materials there are.
     * \return The number of materials.
     */
    [[nodiscard]] std::size_t GetCount() const;

    /**
     * \brief Tells whoever keeps a copy of the materials when to copy them again.
     * \return Another number whenever a material changes: see Update().
     */
    [[nodiscard]] uint32_t GetVersion() const;

#pragma endregion

#pragma region References

    /**
     * \brief Counts one more reference to a material. The Material components and HeldMaterial do it by themselves.
     * \param handle The handle to the material. Nothing happens if it has been released.
     */
    void AddReference(Handle<MaterialAsset> handle);

    /**
     * \brief Counts one less reference to a material, which goes with the last one.
     * \param handle The handle to the material, given to AddReference() before. Nothing happens if it has been
     *  released.
     */
    void Release(Handle<MaterialAsset> handle);

#pragma endregion

private:
    void _addTextureReferences(const MaterialAsset& material);

    void _releaseTextures(const MaterialAsset& material);

    TextureStore& _textures;

    SlotMap<MaterialAsset> _materials{};

    uint32_t _version{0};

    // Last: it uses the store.
    ComponentReferences<Material, MaterialStore> _references;
};

/**
 * \brief Keeps a material alive, with its textures.
 */
using HeldMaterial = AssetHolder<MaterialStore, MaterialAsset>;
