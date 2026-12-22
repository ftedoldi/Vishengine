#pragma once

#include "AssetStores/Handle.h"
#include "AssetStores/MaterialAsset.h"
#include "AssetStores/MaterialStore.h"
#include "AssetStores/MeshAsset.h"
#include "AssetStores/MeshStore.h"

#include <cstdint>
#include <map>
#include <span>
#include <vector>

struct DrawableKey {
    Handle<MeshAsset> Mesh{};
    Handle<MaterialAsset> Material{};

    auto operator<=>(const DrawableKey&) const = default;
};

/// @brief A mesh with a material, and how many instances of the scene are drawn with them.
struct Drawable {
    DrawableKey Key{};
    /// @brief 0 when its ID is free.
    uint32_t InstanceCount{0};
};

/// @brief The different pairs of a mesh and a material that a scene draws. Each has an ID, which stays while it has instances.
class SceneDrawables {
public:
    /// @return The ID of the drawable, new if it had no instances.
    [[nodiscard]] uint32_t AddInstance(const DrawableKey& key);

    /// @pre The drawable has an instance.
    void RemoveInstance(uint32_t drawableID);

    /// @brief All of them, by ID, with the free ones.
    [[nodiscard]] std::span<const Drawable> GetAll() const;

private:
    // By ID.
    std::vector<Drawable> _drawables{};

    std::vector<uint32_t> _freeIDs{};

    std::map<DrawableKey, uint32_t> _ids{};
};
