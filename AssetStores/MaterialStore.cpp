#include "MaterialStore.h"

MaterialStore::MaterialStore(entt::registry& registry, TextureStore& textures) : _textures{textures}, _references{registry, *this} {}

#pragma region Materials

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
        ++_version;
    }
}

#pragma endregion

#pragma region Getters

const MaterialAsset* MaterialStore::Get(const Handle<MaterialAsset> handle) const {
    return _materials.Get(handle);
}

std::size_t MaterialStore::GetCount() const {
    return _materials.GetCount();
}

uint32_t MaterialStore::GetVersion() const {
    return _version;
}

#pragma endregion

#pragma region References

void MaterialStore::AddReference(const Handle<MaterialAsset> handle) {
    _materials.AddReference(handle);
}

void MaterialStore::Release(const Handle<MaterialAsset> handle) {
    if (_materials.RemoveReference(handle)) {
        _releaseTextures(*_materials.Get(handle));
        _materials.Remove(handle);
    }
}

#pragma endregion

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
