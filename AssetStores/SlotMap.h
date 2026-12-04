#pragma once

#include "Handle.h"

#include <cassert>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

// Keeps values and gives handles to them. The slots of the removed values are used again, so the indices stay small.
// Every value has a reference count, that starts from 0.
// HandleTag: what the handles are said to refer to, when it is not exactly the type of the values.
template<typename T, typename HandleTag = T>
class SlotMap {
public:
    using HandleType = Handle<HandleTag>;

#pragma region Values

    HandleType Add(T value);

    // Does nothing if the value has already been removed.
    void Remove(HandleType handle);

#pragma endregion

#pragma region Getters

    // Null if the value has been removed. Valid until a value is added. One function for both: the value is const when the map is.
    template<typename Self>
    [[nodiscard]] auto* Get(this Self& self, HandleType handle);

    // Number of values.
    [[nodiscard]] std::size_t GetCount() const;

#pragma endregion

#pragma region References

    void AddReference(HandleType handle);

    // Returns whether it was the last reference.
    [[nodiscard]] bool RemoveReference(HandleType handle);

#pragma endregion

    // Calls visit(handle, value) for every value.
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
typename SlotMap<T, HandleTag>::HandleType SlotMap<T, HandleTag>::Add(T value) {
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
