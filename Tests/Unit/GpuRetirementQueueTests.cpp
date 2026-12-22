#include "Platform/Gpu/GpuRetirementQueue.h"

#include <gtest/gtest.h>

#include <memory>
#include <vector>

TEST(GpuRetirementQueue, DestroysWhatIsDoneInTheOrderItCame) {
    std::vector<int> destroyed{};
    GpuRetirementQueue queue{};
    queue.Add(1, [&destroyed] { destroyed.push_back(1); });
    queue.Add(2, [&destroyed] { destroyed.push_back(2); });
    queue.Add(2, [&destroyed] { destroyed.push_back(3); });
    queue.Add(3, [&destroyed] { destroyed.push_back(4); });

    queue.Collect(0);
    EXPECT_TRUE(destroyed.empty()) << "the GPU did nothing yet";

    queue.Collect(2);
    EXPECT_EQ(destroyed, (std::vector{1, 2, 3})) << "the serial 3 is still running";
}

TEST(GpuRetirementQueue, DestroysOnlyOnce) {
    int count{0};
    GpuRetirementQueue queue{};
    queue.Add(1, [&count] { ++count; });

    queue.Collect(1);
    queue.Collect(5);
    EXPECT_EQ(count, 1);
}

TEST(GpuRetirementQueue, KeepsAnOwnerUntilItsCommandsAreDone) {
    const auto observed{std::make_shared<int>(7)};
    GpuRetirementQueue queue{};
    queue.Add(4, [kept = observed] {});
    EXPECT_EQ(observed.use_count(), 2);

    queue.Collect(3);
    EXPECT_EQ(observed.use_count(), 2);
    queue.Collect(4);
    EXPECT_EQ(observed.use_count(), 1);
}
