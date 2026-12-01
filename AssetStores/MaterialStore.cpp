#include "MaterialStore.h"

MaterialStore::MaterialStore(entt::registry& registry, TextureStore& textures) : _textures{textures}, _references{registry, *this} {}

Handle<MaterialAsset> MaterialStore::Add(const MaterialAsset& material) {
    _addTextureReferences(material);
    return _materials.Add(material);
}

Handle<MaterialAsset> MaterialStore::FindOrAdd(const MaterialAsset& material) {
    Handle<MaterialAsset> found{};
    _materials.ForEach([&](const Handle<MaterialAsset> handle, const MaterialAsset& other) {
        if (other == material) {
            found = handle;
        }
    });
    return found ? found : Add(material);
}

void MaterialStore::Update(const Handle<MaterialAsset> handle, const MaterialAsset& material) {
    if (auto* const current{_materials.Get(handle)}) {
        // First the new ones: some may be the same.
        _addTextureReferences(material);
        _releaseTextures(*current);
        *current = material;
    }
}

void MaterialStore::Release(const Handle<MaterialAsset> handle) {
    if (_materials.RemoveReference(handle)) {
        _releaseTextures(*_materials.Get(handle));
        _materials.Remove(handle);
    }
}

void MaterialStore::_addTextureReferences(const MaterialAsset& material) {
    for (const auto texture : {material.TextureDiffuse, material.TextureSpecular, material.TextureNormal}) {
        _textures.AddReference(texture);
    }
}

void MaterialStore::_releaseTextures(const MaterialAsset& material) {
    for (const auto texture : {material.TextureDiffuse, material.TextureSpecular, material.TextureNormal}) {
        _textures.Release(texture);
    }
}
