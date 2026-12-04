#pragma once

#include "Handle.h"

#include <concepts>
#include <utility>

// Keeps an asset alive as long as it exists, even when no component refers to it: e.g. the mesh that a game gives to the objects it
// makes from time to time, which would otherwise be released with the last of them, leaving the game a handle to nothing.
// Store is the store of the asset (see the aliases next to them, e.g. HeldMesh), and must outlive it. It can be moved, not copied.
template<typename Store, typename Asset>
    requires requires(Store& store, const Handle<Asset> handle) {
        store.AddReference(handle);
        store.Release(handle);
    }

class AssetHolder {
public:
    AssetHolder() = default;

    AssetHolder(Store& store, Handle<Asset> handle);

    ~AssetHolder();

    AssetHolder(const AssetHolder&) = delete("a holder is one reference: move it");

    AssetHolder& operator=(const AssetHolder&) = delete("a holder is one reference: move it");

    AssetHolder(AssetHolder&& other) noexcept;

    AssetHolder& operator=(AssetHolder&& other) noexcept;

    // Null if it holds nothing.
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
