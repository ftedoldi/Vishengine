#include "Support/GlmTesting.h"
#include "Support/ParticleTesting.h"

#include "Physics/Contacts/ContactCandidates.h"
#include "Physics/Contacts/ParticlePaths.h"
#include "Physics/Particles/ParticleArrays.h"

#include <glm/vec3.hpp>
#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <set>
#include <vector>

using testing::Contains;
using testing::ElementsAre;
using testing::Not;
using testing::SizeIs;

namespace {

class ParticlePathsTest : public testing::Test {
protected:
    // In a step of a second: a velocity is how far a particle goes.
    void Build(const std::vector<ParticleTesting::LoneParticle>& particles) {
        Particles = ParticleTesting::MakeArrays(particles);
        Paths.Build(Candidates.Choose(Particles, particles.size(), {}, 0.f, 1.f));
    }

    [[nodiscard]] std::set<uint32_t> LooseNear(const glm::vec3 position) const {
        std::set<uint32_t> found{};
        Paths.ForEachLooseNear(position, ParticleTesting::BlockRadius + Paths.GetStraightReach(), [&](const uint32_t index) { found.insert(index); });
        return found;
    }

    [[nodiscard]] std::set<uint32_t> GroupedNear(const glm::vec3 position) const {
        std::set<uint32_t> found{};
        Paths.ForEachGroupedNear(position, ParticleTesting::BlockRadius + Paths.GetStraightReach(), [&](const uint32_t index) { found.insert(index); });
        return found;
    }

    [[nodiscard]] std::vector<glm::vec3> StoppedPlaces(const uint32_t index) const {
        std::vector<glm::vec3> places{};
        Paths.ForEachStoppedPlace(index, [&](const glm::vec3 place) { places.push_back(place); });
        return places;
    }

    ParticleArrays Particles{};
    ContactCandidates Candidates{};
    ParticlePaths Paths{};
};

}

TEST_F(ParticlePathsTest, WhatGoesTogetherHasOnePointEachHoweverFast) {
    Build({{.Position = {0.f, 0.f, 0.f}, .Velocity = {0.f, -50.f, 0.f}},
           {.Position = {1.f, 0.f, 0.f}, .Velocity = {0.f, -50.f, 0.f}},
           {.Position = {2.f, 0.f, 0.f}, .Velocity = {0.f, -50.f, 0.f}}});
    EXPECT_FALSE(Paths.HasSeveralPoints());
    EXPECT_THAT(Paths.GetPoints(1), ElementsAre(glm::vec3{1.f, 0.f, 0.f}));
}

TEST_F(ParticlePathsTest, WhatGoesAnotherWayHasPointsAllAlongItsPath) {
    Build({{.Position = {0.f, 0.f, 0.f}}, {.Position = {5.f, 0.f, 0.f}}, {.Position = {0.f, 3.f, 0.f}, .Velocity = {5.f, 0.f, 0.f}}});
    EXPECT_TRUE(Paths.HasSeveralPoints());
    EXPECT_THAT(Paths.GetPoints(0), SizeIs(1));
    // A radius apart.
    const auto points{Paths.GetPoints(2)};
    ASSERT_THAT(points, SizeIs(50));
    EXPECT_NEAR(points.front().x, 0.05f, 1e-4f);
    EXPECT_NEAR(points.back().x, 4.95f, 1e-4f);
    for (const auto x : {0.f, 2.5f, 5.f}) {
        EXPECT_THAT(LooseNear({x, 3.f, 0.f}), Contains(2)) << x;
    }
}

TEST_F(ParticlePathsTest, TheParticlesOfTheObjectsAreFoundApart) {
    Build({{.Position = {0.f, 0.f, 0.f}, .Group = 1}, {.Position = {0.1f, 0.f, 0.f}}, {.Position = {9.f, 0.f, 0.f}}});
    EXPECT_THAT(GroupedNear({0.f, 0.f, 0.f}), ElementsAre(0));
    EXPECT_THAT(LooseNear({0.f, 0.f, 0.f}), Contains(1));
    EXPECT_THAT(LooseNear({0.f, 0.f, 0.f}), Not(Contains(0)));
}

TEST_F(ParticlePathsTest, WhatIsStoppedIsLookedForWhereTheOthersLeaveIt) {
    // They fall by 1 m together. Stopped at once, one of them is 1 m behind: over where it began, for who falls.
    Build({{.Position = {0.f, 0.f, 0.f}, .Velocity = {0.f, -1.f, 0.f}}, {.Position = {5.f, 0.f, 0.f}, .Velocity = {0.f, -1.f, 0.f}}});
    const auto places{StoppedPlaces(0)};
    const auto [lowest, highest]{std::ranges::minmax(places, {}, &glm::vec3::y)};
    EXPECT_NEAR(lowest.y, 0.f, 1e-5f);
    EXPECT_NEAR(highest.y, 1.f, 0.1f);
    EXPECT_GT(Paths.GetStoppedReach(), Paths.GetStraightReach());
}

TEST_F(ParticlePathsTest, AtRestThereIsNowhereToGoBackTo) {
    Build({{.Position = {0.f, 0.f, 0.f}}, {.Position = {5.f, 0.f, 0.f}}});
    EXPECT_THAT(StoppedPlaces(1), ElementsAre(glm::vec3{5.f, 0.f, 0.f}));
}
