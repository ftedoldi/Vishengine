#include "AssetStores/Handle.h"
#include "AssetStores/SlotMap.h"

#include <gmock/gmock.h>

#include <memory>
#include <string>
#include <vector>

using testing::ElementsAre;

TEST(Handle, IsNullByDefault) {
    EXPECT_FALSE(Handle<int>{});
    EXPECT_TRUE((Handle<int>{0, 1}));
}

TEST(SlotMap, KeepsTheValues) {
    SlotMap<std::string> map{};
    const auto a{map.Add("a")};
    const auto b{map.Add("b")};
    EXPECT_NE(a, b);
    EXPECT_EQ(*map.Get(a), "a");
    EXPECT_EQ(*map.Get(b), "b");
    EXPECT_EQ(map.GetCount(), 2u);
}

TEST(SlotMap, NullAndUnknownHandlesReferToNothing) {
    SlotMap<int> map{};
    EXPECT_EQ(map.Get(Handle<int>{}), nullptr);
    EXPECT_EQ(map.Get(Handle<int>{5, 1}), nullptr);
    EXPECT_NO_FATAL_FAILURE(map.Remove(Handle<int>{}));
    EXPECT_NO_FATAL_FAILURE(map.AddReference(Handle<int>{5, 1}));
    EXPECT_FALSE(map.RemoveReference(Handle<int>{}));
}

TEST(SlotMap, HandlesToRemovedValuesAreRecognized) {
    SlotMap<std::string> map{};
    const auto chair{map.Add("chair")};
    map.Remove(chair);
    EXPECT_EQ(map.Get(chair), nullptr);
    // The same slot.
    const auto table{map.Add("table")};
    EXPECT_EQ(table.Index, chair.Index);
    EXPECT_NE(table, chair);
    EXPECT_EQ(map.Get(chair), nullptr);
    EXPECT_EQ(*map.Get(table), "table");
    map.Remove(chair);
    EXPECT_EQ(*map.Get(table), "table") << "the old handle must not remove the new value";
    EXPECT_EQ(map.GetCount(), 1u);
}

TEST(SlotMap, TheSlotsAreReused) {
    SlotMap<int> map{};
    for (int i{0}; i < 100; ++i) {
        const auto handle{map.Add(i)};
        EXPECT_EQ(handle.Index, 0u);
        map.Remove(handle);
    }
}

TEST(SlotMap, ReferencesAreCounted) {
    SlotMap<int> map{};
    const auto handle{map.Add(1)};
    map.AddReference(handle);
    map.AddReference(handle);
    EXPECT_FALSE(map.RemoveReference(handle));
    EXPECT_TRUE(map.RemoveReference(handle));
    map.AddReference(handle);
    map.Remove(handle);
    const auto other{map.Add(2)};
    map.AddReference(other);
    EXPECT_FALSE(map.RemoveReference(handle)) << "of a value that no longer exists";
    EXPECT_TRUE(map.RemoveReference(other));
}

TEST(SlotMap, ReleasesTheRemovedValues) {
    SlotMap<std::shared_ptr<int>> map{};
    const auto value{std::make_shared<int>(1)};
    const auto handle{map.Add(value)};
    EXPECT_EQ(value.use_count(), 2);
    map.Remove(handle);
    EXPECT_EQ(value.use_count(), 1);
}

TEST(SlotMap, VisitsTheValues) {
    SlotMap<int> map{};
    map.Add(1);
    const auto removed{map.Add(2)};
    map.Add(3);
    map.Remove(removed);
    std::vector<int> values{};
    map.ForEach([&](const Handle<int> handle, const int value) {
        values.push_back(value);
        EXPECT_EQ(*map.Get(handle), value);
    });
    EXPECT_THAT(values, ElementsAre(1, 3));
}
