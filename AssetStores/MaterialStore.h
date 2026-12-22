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

// Owns the materials. A material is released, along with the textures that nothing else uses, with the last Material component or
// HeldMaterial that refers to it; one that has never been used stays.
class MaterialStore {
public:
    MaterialStore(entt::registry& registry, TextureStore& textures);

#pragma region Materials

    Handle<MaterialAsset> Add(const MaterialAsset& material);

    // The same as Add(), unless there is already an identical material.
    Handle<MaterialAsset> FindOrAdd(const MaterialAsset& material);

    // Changes a material, for all the entities that use it.
    void Update(Handle<MaterialAsset> handle, const MaterialAsset& material);

#pragma endregion

#pragma region Getters

    // Null if it has been released. Valid until a material is added.
    [[nodiscard]] const MaterialAsset* Get(Handle<MaterialAsset> handle) const;

    [[nodiscard]] std::size_t GetCount() const;

    // Another number whenever a material changes (see Update): for what keeps a copy of them, as GpuScene.
    [[nodiscard]] uint32_t GetVersion() const;

#pragma endregion

#pragma region References

    // Called for the Material components, and by HeldMaterial.
    void AddReference(Handle<MaterialAsset> handle);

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

// Keeps a material alive, with its textures, see AssetHolder.
using HeldMaterial = AssetHolder<MaterialStore, MaterialAsset>;
