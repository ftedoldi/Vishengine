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

/**
 * \brief The mesh and the material that something is drawn with.
 */
struct DrawableKey {
    Handle<MeshAsset> Mesh{};
    Handle<MaterialAsset> Material{};

    auto operator<=>(const DrawableKey&) const = default;
};

/**
 * \brief A mesh with a material, and how many instances of the scene are drawn with them.
 */
struct Drawable {
    DrawableKey Key{};

    /**
     * \brief How many instances are drawn with it, 0 when its ID is free.
     */
    uint32_t InstanceCount{0};
};

/**
 * \brief The different pairs of a mesh and a material that a scene draws. Each has an ID, which stays while it has
 *  instances.
 */
class SceneDrawables {
public:
    /**
     * \brief Counts more instances of a drawable.
     * \param key The mesh and the material of the instances.
     * \param count How many they are, at least 1.
     * \return The ID of the drawable, a new one if it had no instances.
     */
    [[nodiscard]] uint32_t AddInstances(const DrawableKey& key, uint32_t count);

    /**
     * \brief Counts less instances of a drawable. Without instances its ID is free, and another drawable may get it.
     * \param drawableID The ID of the drawable.
     * \param count How many they are, no more than it has.
     */
    void RemoveInstances(uint32_t drawableID, uint32_t count);

    /**
     * \brief Gives all the drawables.
     * \return The drawables by ID, with the free ones. Valid until an instance is added.
     */
    [[nodiscard]] std::span<const Drawable> GetAll() const;

private:
    // By ID.
    std::vector<Drawable> _drawables{};

    std::vector<uint32_t> _freeIDs{};

    std::map<DrawableKey, uint32_t> _ids{};
};
