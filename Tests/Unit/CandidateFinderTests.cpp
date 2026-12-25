#include "Support/ParticleTesting.h"

#include "Physics/Contacts/CandidateFinder.h"
#include "Physics/Contacts/CandidateParticles.h"
#include "Physics/Particles/ParticleArrays.h"

#include <glm/vec3.hpp>
#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <span>
#include <vector>

using testing::ElementsAre;
using testing::IsEmpty;

namespace {

constexpr float Slack{0.01f};

// In a step of a second: a velocity is how far a particle goes.
CandidateParticles Choose(CandidateFinder& finder, const ParticleArrays& particles, const std::span<const FixedParticleMove> moves = {}) {
    return finder.Choose(particles, particles.Positions.size(), moves, Slack, 1.f);
}

}

TEST(CandidateFinder, AllTheOnesWithoutAGroupThatHaveARadiusAreChosen) {
    const auto particles{ParticleTesting::MakeArrays({{.Position = {0.f, 0.f, 0.f}},
                                                      {.Position = {1.f, 0.f, 0.f}, .Radius = 0.f},
                                                      {.Position = {90.f, 0.f, 0.f}, .Radius = 0.3f}})};
    CandidateFinder finder{};
    const auto candidates{Choose(finder, particles)};
    EXPECT_THAT(candidates.Places, ElementsAre(0, 2));
    EXPECT_THAT(candidates.NearObjects, ElementsAre(0, 0));
    EXPECT_FLOAT_EQ(candidates.MaxRadius, 0.3f);
    EXPECT_THAT(finder.GetCollidingParticles(), ElementsAre(0, 2));
    EXPECT_EQ(finder.GetCandidateParticleCount(), 2);
}

TEST(CandidateFinder, OneParticleAloneIsNotChosen) {
    const auto particles{ParticleTesting::MakeArrays({{.Position = {0.f, 0.f, 0.f}}})};
    CandidateFinder finder{};
    EXPECT_THAT(Choose(finder, particles).Places, IsEmpty());
    // The planes and the solids still push it.
    EXPECT_THAT(finder.GetCollidingParticles(), ElementsAre(0));
}

TEST(CandidateFinder, TheFreePlacesAtTheEndAreNotLookedAt) {
    const auto particles{ParticleTesting::MakeArrays({{.Position = {0.f, 0.f, 0.f}}, {.Position = {1.f, 0.f, 0.f}}, {.Position = {2.f, 0.f, 0.f}}})};
    CandidateFinder finder{};
    EXPECT_THAT(finder.Choose(particles, 2, {}, Slack, 1.f).Places, ElementsAre(0, 1));
}

TEST(CandidateFinder, AnObjectIsChosenOnlyWhereSomethingElseComesNear) {
    // An object as long as 2 m along X, and a particle that falls onto its end.
    const auto particles{ParticleTesting::MakeArrays({{.Position = {0.f, 0.f, 0.f}, .Group = 1},
                                                      {.Position = {1.f, 0.f, 0.f}, .Group = 1},
                                                      {.Position = {2.f, 0.f, 0.f}, .Group = 1},
                                                      {.Position = {2.f, 3.f, 0.f}, .Velocity = {0.f, -4.f, 0.f}}})};
    CandidateFinder finder{};
    const auto candidates{Choose(finder, particles)};
    EXPECT_THAT(candidates.Places, ElementsAre(2, 3));
    // Each keeps its own motion.
    EXPECT_THAT(candidates.Motions, ElementsAre(glm::vec3{0.f}, glm::vec3{0.f, -4.f, 0.f}));
    EXPECT_THAT(candidates.NearObjects, ElementsAre(0, 0));
}

TEST(CandidateFinder, TwoObjectsNearEachOtherAreMarked) {
    const auto particles{ParticleTesting::MakeArrays({{.Position = {0.f, 0.f, 0.f}, .Group = 1},
                                                      {.Position = {0.1f, 0.f, 0.f}, .Group = 2},
                                                      {.Position = {9.f, 0.f, 0.f}, .Group = 3}})};
    CandidateFinder finder{};
    const auto candidates{Choose(finder, particles)};
    EXPECT_THAT(candidates.Places, ElementsAre(0, 1));
    EXPECT_THAT(candidates.NearObjects, ElementsAre(1, 1));
}

TEST(CandidateFinder, AFixedParticleGoesWhereItIsPut) {
    const auto particles{ParticleTesting::MakeArrays({{.Position = {0.f, 0.f, 0.f}}, {.Position = {1.f, 0.f, 0.f}, .InverseMass = 0.f}})};
    const std::vector<FixedParticleMove> moves{{.Particle = 1, .Start = {1.f, 0.f, 0.f}, .Target = {1.f, 2.f, 0.f}}};
    CandidateFinder finder{};
    EXPECT_THAT(Choose(finder, particles, moves).Motions, ElementsAre(glm::vec3{0.f}, glm::vec3{0.f, 2.f, 0.f}));
}
