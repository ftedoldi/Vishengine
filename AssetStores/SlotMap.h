#pragma once

#include "Handle.h"

#include <cassert>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

/**
 * \brief Keeps values and gives handles to them, whose indices stay small. Every value has a count of its references,
 *  which starts from 0.
 * \tparam T The type of the values.
 * \tparam HandleTag What the handles are said to refer to, when it is not exactly the type of the values.
 */
template<typename T, typename HandleTag = T>
class SlotMap {
public:
    /**
     * \brief The handle to a value.
     */
    using HandleType = Handle<HandleTag>;

#pragma region Values

    /**
     * \brief Adds a value.
     * \param value The value to keep.
     * \return The handle to the value.
     */
    HandleType Add(T value);

    /**
     * \brief Removes a value, whatever its references. The handles to it are recognized as old ones.
     * \param handle The handle to the value. Nothing happens if it has already been removed.
     */
    void Remove(HandleType handle);

#pragma endregion

#pragma region Getters

    /**
     * \brief Finds a value.
     * \tparam Self The type of the map: the value is const when the map is.
     * \param handle The handle to the value.
     * \return The value, null if it has been removed. Valid until a value is added.
     */
    template<typename Self>
    [[nodiscard]] auto* Get(this Self& self, HandleType handle);

    /**
     * \brief Tells how many values there are.
     * \return The number of values.
     */
    [[nodiscard]] std::size_t GetCount() const;

#pragma endregion

#pragma region References

    /**
     * \brief Counts one more reference to a value.
     * \param handle The handle to the value. Nothing happens if it has been removed.
     */
    void AddReference(HandleType handle);

    /**
     * \brief Counts one less reference to a value, which stays also after the last one.
     * \param handle The handle to the value, which has a reference. Nothing happens if it has been removed.
     * \return Whether it was the last reference.
     */
    [[nodiscard]] bool RemoveReference(HandleType handle);

#pragma endregion

    /**
     * \brief Goes through the values.
     * \tparam Visit A callable that takes a handle and a value.
     * \param visit Called for every value, with its handle. It must not change the map.
     */
    template<typename Visit>
        requires std::invocable<const Visit&, HandleType, const T&>
    void ForEach(const Visit& visit) const;

private:
    struct Slot {
        std::optional<T> Value{};
        uint32_t Generation{1};
        uint32_t ReferenceCount{0};
    };

    std::vector<Slot> _slots{};

    std::vector<uint32_t> _freeSlots{};

    std::size_t _count{0};
};

#pragma region Values

template<typename T, typename HandleTag>
SlotMap<T, HandleTag>::HandleType SlotMap<T, HandleTag>::Add(T value) {
    uint32_t index{};
    if (_freeSlots.empty()) {
        index = static_cast<uint32_t>(_slots.size());
        _slots.emplace_back();
    } else {
        index = _freeSlots.back();
        _freeSlots.pop_back();
    }
    _slots[index].Value.emplace(std::move(value));
    ++_count;
    return HandleType{index, _slots[index].Generation};
}

template<typename T, typename HandleTag>
void SlotMap<T, HandleTag>::Remove(const HandleType handle) {
    if (!Get(handle)) {
        return;
    }
    auto& slot{_slots[handle.Index]};
    slot.Value.reset();
    slot.ReferenceCount = 0;
    // The handles to the value are no longer valid.
    ++slot.Generation;
    _freeSlots.push_back(handle.Index);
    --_count;
}

#pragma endregion

#pragma region Getters

template<typename T, typename HandleTag>
template<typename Self>
auto* SlotMap<T, HandleTag>::Get(this Self& self, const HandleType handle) {
    auto* const slot{handle.Index < self._slots.size() ? &self._slots[handle.Index] : nullptr};
    return slot && slot->Generation == handle.Generation && slot->Value ? &*slot->Value : nullptr;
}

template<typename T, typename HandleTag>
std::size_t SlotMap<T, HandleTag>::GetCount() const {
    return _count;
}

#pragma endregion

#pragma region References

template<typename T, typename HandleTag>
void SlotMap<T, HandleTag>::AddReference(const HandleType handle) {
    if (Get(handle)) {
        ++_slots[handle.Index].ReferenceCount;
    }
}

template<typename T, typename HandleTag>
bool SlotMap<T, HandleTag>::RemoveReference(const HandleType handle) {
    if (!Get(handle)) {
        return false;
    }
    auto& referenceCount{_slots[handle.Index].ReferenceCount};
    assert(referenceCount > 0);
    return --referenceCount == 0;
}

#pragma endregion

template<typename T, typename HandleTag>
template<typename Visit>
    requires std::invocable<const Visit&, Handle<HandleTag>, const T&>
void SlotMap<T, HandleTag>::ForEach(const Visit& visit) const {
    for (uint32_t index{0}; index < _slots.size(); ++index) {
        if (_slots[index].Value) {
            visit(HandleType{index, _slots[index].Generation}, *_slots[index].Value);
        }
    }
}
