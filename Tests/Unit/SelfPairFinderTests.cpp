#include "Support/ParticleTesting.h"

#include "Physics/Contacts/CandidateContacts.h"
#include "Physics/Contacts/SelfPairFinder.h"
#include "Physics/Particles/ParticleArrays.h"
#include "Physics/Particles/ParticleRange.h"

#include <glm/vec3.hpp>
#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <vector>

using testing::IsEmpty;
using testing::SizeIs;

namespace {

constexpr float SelfDistance{0.1f};
constexpr uint32_t Substeps{10};

// A thread of three particles, folded so that its ends are 5 cm apart.
class SelfPairFinderTest : public testing::Test {
protected:
    SelfPairFinderTest() {
        Particles.RestPositions = {{0.f, 0.f, 0.f}, {0.1f, 0.f, 0.f}, {0.2f, 0.f, 0.f}};
        std::ranges::fill(Particles.SelfDistances, SelfDistance);
    }

    [[nodiscard]] std::vector<CandidatePair> Find() {
        std::vector<CandidatePair> pairs{};
        Finder.Find(Particles, std::array{ParticleRange{.First = 0, .Count = 3}}, Substeps, pairs);
        return pairs;
    }

    ParticleArrays Particles{ParticleTesting::MakeArrays({{.Position = {0.f, 0.f, 0.f}, .Group = 1},
                                                         {.Position = {0.05f, 0.1f, 0.f}, .Group = 1},
                                                         {.Position = {0.05f, 0.f, 0.f}, .Group = 1}})};
    SelfPairFinder Finder{};
};

}

TEST_F(SelfPairFinderTest, TwoThatAreApartAtRestAreFoundOnceWhenTheyAreNear) {
    const auto pairs{Find()};
    ASSERT_THAT(pairs, SizeIs(1));
    EXPECT_EQ(pairs[0].First, 0);
    EXPECT_EQ(pairs[0].Second, 2);
    EXPECT_FLOAT_EQ(pairs[0].Distance, SelfDistance);
}

TEST_F(SelfPairFinderTest, TwoThatCannotMeetInTheStepAreNotFound) {
    // Kept apart by 0.1 m, they travel a fifth of it in each substep.
    Particles.Positions[2] = {0.31f, 0.f, 0.f};
    EXPECT_THAT(Find(), IsEmpty());
    Particles.Positions[2] = {0.29f, 0.f, 0.f};
    EXPECT_THAT(Find(), SizeIs(1));
}

TEST_F(SelfPairFinderTest, TwoThatNothingMovesAreNotFound) {
    Particles.InverseMasses = {0.f, 1.f, 0.f};
    EXPECT_THAT(Find(), IsEmpty());
}

TEST_F(SelfPairFinderTest, ThePairsAreAddedToTheOnesThatAreThere) {
    std::vector pairs{CandidatePair{.First = 7, .Second = 8}};
    Finder.Find(Particles, std::array{ParticleRange{.First = 0, .Count = 3}}, Substeps, pairs);
    ASSERT_THAT(pairs, SizeIs(2));
    EXPECT_EQ(pairs[0].First, 7);
}
