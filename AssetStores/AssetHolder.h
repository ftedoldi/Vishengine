#pragma once

#include "Handle.h"

#include <concepts>
#include <utility>

/**
 * \brief Keeps an asset alive as long as it exists, even when no component refers to it, as HeldMesh does for a mesh
 *  that is given to objects made from time to time. It can be moved, not copied.
 * \tparam Store The type of the store of the asset.
 * \tparam Asset The type of the asset.
 */
template<typename Store, typename Asset>
    requires requires(Store& store, const Handle<Asset> handle) {
        store.AddReference(handle);
        store.Release(handle);
    }

class AssetHolder {
public:
    AssetHolder() = default;

    /**
     * \brief Keeps an asset alive from now on.
     * \param store The store of the asset. It outlives the holder.
     * \param handle The asset to keep.
     */
    AssetHolder(Store& store, Handle<Asset> handle);

    ~AssetHolder();

    AssetHolder(const AssetHolder&) = delete("a holder is one reference: move it");

    AssetHolder& operator=(const AssetHolder&) = delete("a holder is one reference: move it");

    AssetHolder(AssetHolder&& other) noexcept;

    AssetHolder& operator=(AssetHolder&& other) noexcept;

    /**
     * \brief Tells which asset is kept.
     * \return The handle to the asset, null if it holds nothing.
     */
    [[nodiscard]] Handle<Asset> Get() const;

private:
    void _release();

    Store* _store{};

    Handle<Asset> _handle{};
};

template<typename Store, typename Asset>
    requires requires(Store& store, const Handle<Asset> handle) {
        store.AddReference(handle);
        store.Release(handle);
    }

AssetHolder<Store, Asset>::AssetHolder(Store& store, const Handle<Asset> handle) : _store{&store}, _handle{handle} {
    store.AddReference(handle);
}

template<typename Store, typename Asset>
    requires requires(Store& store, const Handle<Asset> handle) {
        store.AddReference(handle);
        store.Release(handle);
    }

AssetHolder<Store, Asset>::~AssetHolder() {
    _release();
}

template<typename Store, typename Asset>
    requires requires(Store& store, const Handle<Asset> handle) {
        store.AddReference(handle);
        store.Release(handle);
    }

AssetHolder<Store, Asset>::AssetHolder(AssetHolder&& other) noexcept :
    _store{std::exchange(other._store, nullptr)}, _handle{std::exchange(other._handle, {})} {}

template<typename Store, typename Asset>
    requires requires(Store& store, const Handle<Asset> handle) {
        store.AddReference(handle);
        store.Release(handle);
    }

AssetHolder<Store, Asset>& AssetHolder<Store, Asset>::operator=(AssetHolder&& other) noexcept {
    if (this != &other) {
        _release();
        _store = std::exchange(other._store, nullptr);
        _handle = std::exchange(other._handle, {});
    }
    return *this;
}

template<typename Store, typename Asset>
    requires requires(Store& store, const Handle<Asset> handle) {
        store.AddReference(handle);
        store.Release(handle);
    }

Handle<Asset> AssetHolder<Store, Asset>::Get() const {
    return _handle;
}

template<typename Store, typename Asset>
    requires requires(Store& store, const Handle<Asset> handle) {
        store.AddReference(handle);
        store.Release(handle);
    }

void AssetHolder<Store, Asset>::_release() {
    if (_store) {
        _store->Release(_handle);
        _store = nullptr;
    }
}
