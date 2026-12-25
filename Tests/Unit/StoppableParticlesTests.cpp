#include "Support/ParticleTesting.h"

#include "DataStructures/Plane.h"
#include "Physics/Colliders/MovingPlanes.h"
#include "Physics/Colliders/MovingSolids.h"
#include "Physics/Colliders/Solid.h"
#include "Physics/Contacts/CandidateFinder.h"
#include "Physics/Contacts/CandidateParticles.h"
#include "Physics/Contacts/StoppableParticles.h"
#include "Physics/Particles/ParticleArrays.h"

#include <glm/vec3.hpp>
#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <array>

using testing::ElementsAre;
using testing::IsEmpty;

namespace {

// One goes down, one goes up, one is still, and one that nothing moves goes down.
class StoppableParticlesTest : public testing::Test {
protected:
    ParticleArrays Particles{ParticleTesting::MakeArrays({{.Position = {0.f, 5.f, 0.f}, .Velocity = {0.f, -4.8f, 0.f}}, {.Position = {1.f, 5.f, 0.f}, .Velocity = {0.f, 4.8f, 0.f}},
                                                          {.Position = {2.f, 5.f, 0.f}}, {.Position = {3.f, 5.f, 0.f}, .Velocity = {0.f, -4.8f, 0.f}, .InverseMass = 0.f}})};
    CandidateFinder Finder{};
    // In a step of a second: a velocity is how far a particle goes.
    CandidateParticles Candidates{Finder.Choose(Particles, Particles.Positions.size(), {}, 0.01f, 1.f)};
    MovingPlanes Planes{};
    MovingSolids Solids{};
    StoppableParticles Stoppables{};
};

}

TEST_F(StoppableParticlesTest, NothingStopsAParticleInTheVoid) {
    Stoppables.Find(Candidates, Planes, Solids);
    EXPECT_THAT(Stoppables.Get(), IsEmpty());
    EXPECT_FALSE(Stoppables.IsStill(0));
    EXPECT_TRUE(Stoppables.IsStill(2));
    EXPECT_EQ(Stoppables.GetMovingLooseCount(), 3);
    EXPECT_EQ(Stoppables.GetMovingGroupedCount(), 0);
}

TEST_F(StoppableParticlesTest, AFloorStopsOnlyWhatReachesIt) {
    Planes.Set(std::array{Plane{.Normal = {0.f, 1.f, 0.f}, .Distance = -0.2f}});
    Stoppables.Find(Candidates, Planes, Solids);
    EXPECT_THAT(Stoppables.Get(), ElementsAre(0));
}

TEST_F(StoppableParticlesTest, AFloorThatRisesStopsWhatItComesTo) {
    Planes.Set(std::array{Plane{.Normal = {0.f, 1.f, 0.f}, .Distance = 1.f}});
    Stoppables.Find(Candidates, Planes, Solids);
    EXPECT_THAT(Stoppables.Get(), IsEmpty());
    Planes.Move(0, {.Normal = {0.f, 1.f, 0.f}, .Distance = -0.2f});
    Stoppables.Find(Candidates, Planes, Solids);
    EXPECT_THAT(Stoppables.Get(), ElementsAre(0));
}

TEST_F(StoppableParticlesTest, ASolidStopsWhatCrossesItsWay) {
    Solids.Set(std::array{Solid{.Shape = SolidSphere{0.2f}, .Position = {1.f, 7.f, -3.f}}});
    Stoppables.Find(Candidates, Planes, Solids);
    EXPECT_THAT(Stoppables.Get(), IsEmpty());
    Solids.Move(0, {.Shape = SolidSphere{0.2f}, .Position = {1.f, 7.f, 3.f}});
    Stoppables.Find(Candidates, Planes, Solids);
    EXPECT_THAT(Stoppables.Get(), ElementsAre(1));
}

TEST_F(StoppableParticlesTest, OnlyWhatMovesAndCanBePushedIsAddedAndOnce) {
    Stoppables.Find(Candidates, Planes, Solids);
    for (const auto index : {1u, 1u, 2u, 3u, 0u}) {
        Stoppables.Add(Candidates, index);
    }
    EXPECT_THAT(Stoppables.Get(), ElementsAre(1, 0));
}
