#include "DataStructures/SpatialHash.h"

#include <glm/geometric.hpp>
#include <gmock/gmock.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <map>
#include <random>
#include <vector>

using testing::IsEmpty;
using testing::UnorderedElementsAre;

namespace {

std::vector<uint32_t> All(const std::vector<glm::vec3>& positions) {
    std::vector<uint32_t> points(positions.size());
    for (auto i{0uz}; i < points.size(); ++i) {
        points[i] = static_cast<uint32_t>(i);
    }
    return points;
}

// What a query visits, in order, with how many times each point was visited.
std::map<uint32_t, int> Visited(const SpatialHash& hash, const glm::vec3 position, const float distance) {
    std::map<uint32_t, int> visited{};
    hash.ForEachNear(position, distance, [&](const uint32_t point) { ++visited[point]; });
    return visited;
}

}

TEST(SpatialHash, FindsEveryPointWithinTheDistanceOnce) {
    std::mt19937 random{3};
    std::uniform_real_distribution<float> coordinate{-20.f, 20.f};
    std::vector<glm::vec3> positions{};
    for (int i{0}; i < 2000; ++i) {
        positions.emplace_back(coordinate(random), coordinate(random), coordinate(random));
    }
    constexpr float distance{1.5f};
    SpatialHash hash{};
    hash.Build(positions, All(positions), distance);

    for (auto i{0uz}; i < positions.size(); i += 7) {
        const auto visited{Visited(hash, positions[i], distance)};
        for (const auto& [point, count] : visited) {
            ASSERT_EQ(count, 1) << "point " << point << " visited twice";
        }
        // Against all the points, one by one.
        for (auto j{0uz}; j < positions.size(); ++j) {
            if (glm::distance(positions[i], positions[j]) <= distance) {
                ASSERT_TRUE(visited.contains(static_cast<uint32_t>(j))) << i << " does not see " << j;
            }
        }
    }
}

TEST(SpatialHash, FindsThePointsWhenRoundingPutsTheQueryInFourCells) {
    // A query as wide as a cell covers three cells along an axis, but its two ends are rounded: around 1.4, with cells of 0.2, they fall
    // in cells 5 and 8, which makes four. It is the query of a particle of the largest radius, so it happens in every simulation.
    constexpr float cellSize{0.2f};
    constexpr glm::vec3 query{1.4f, 0.f, 0.f};
    const auto cellOf{[&](const float x) { return static_cast<int>(std::floor(x * (1.f / cellSize))); }};
    ASSERT_EQ(cellOf(query.x + cellSize) - cellOf(query.x - cellSize), 3) << "this is no longer the case that the test is about";

    std::mt19937 random{5};
    std::uniform_real_distribution<float> offset{-1.f, 1.f};
    std::vector<glm::vec3> positions{};
    for (int i{0}; i < 2000; ++i) {
        positions.push_back(query + glm::vec3{offset(random), offset(random), offset(random)});
    }
    SpatialHash hash{};
    hash.Build(positions, All(positions), cellSize);

    const auto visited{Visited(hash, query, cellSize)};
    for (const auto& [point, count] : visited) {
        ASSERT_EQ(count, 1) << "point " << point << " visited twice";
    }
    for (auto i{0uz}; i < positions.size(); ++i) {
        if (glm::distance(query, positions[i]) <= cellSize) {
            ASSERT_TRUE(visited.contains(static_cast<uint32_t>(i))) << "the query does not see " << i;
        }
    }
}

TEST(SpatialHash, OnlyTheGivenPointsAreFound) {
    const std::vector positions{glm::vec3{0.f}, glm::vec3{0.1f}, glm::vec3{0.2f}};
    SpatialHash hash{};
    hash.Build(positions, std::vector<uint32_t>{0, 2}, 1.f);
    EXPECT_THAT(Visited(hash, glm::vec3{0.f}, 1.f), (std::map<uint32_t, int>{{0, 1}, {2, 1}}));
}

TEST(SpatialHash, WorksOnBothSidesOfTheOrigin) {
    // Cells -1 and 0 along each axis are different cells, also for the rounding towards zero of a cast.
    const std::vector positions{glm::vec3{-0.05f}, glm::vec3{0.05f}, glm::vec3{-5.f}};
    SpatialHash hash{};
    hash.Build(positions, All(positions), 0.2f);
    const auto visited{Visited(hash, glm::vec3{-0.05f}, 0.2f)};
    EXPECT_TRUE(visited.contains(0));
    EXPECT_TRUE(visited.contains(1));
}

TEST(SpatialHash, FindsNothingWithoutPoints) {
    SpatialHash hash{};
    EXPECT_THAT(Visited(hash, glm::vec3{0.f}, 1.f), IsEmpty());
    hash.Build({}, {}, 1.f);
    EXPECT_THAT(Visited(hash, glm::vec3{0.f}, 1.f), IsEmpty());
}

TEST(SpatialHash, CanBeBuiltAgain) {
    std::vector positions{glm::vec3{0.f}, glm::vec3{10.f}};
    SpatialHash hash{};
    hash.Build(positions, All(positions), 1.f);
    positions = {glm::vec3{10.f}, glm::vec3{0.f}};
    hash.Build(positions, All(positions), 1.f);
    // Where the points are now; the other one may be seen too, if its cell shares a slot of the small table.
    EXPECT_TRUE(Visited(hash, glm::vec3{0.f}, 0.5f).contains(1));
    EXPECT_TRUE(Visited(hash, glm::vec3{10.f}, 0.5f).contains(0));
}
