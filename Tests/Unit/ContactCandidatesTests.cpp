#include "Support/ParticleTesting.h"

#include "Physics/Contacts/ContactCandidates.h"
#include "Physics/Contacts/SearchedParticles.h"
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
SearchedParticles Choose(ContactCandidates& candidates, const ParticleArrays& particles, const std::span<const FixedParticleMove> moves = {}) {
    return candidates.Choose(particles, particles.Positions.size(), moves, Slack, 1.f);
}

}

TEST(ContactCandidates, AllTheOnesWithoutAGroupThatHaveARadiusAreChosen) {
    const auto particles{ParticleTesting::MakeArrays({{.Position = {0.f, 0.f, 0.f}},
                                                      {.Position = {1.f, 0.f, 0.f}, .Radius = 0.f},
                                                      {.Position = {90.f, 0.f, 0.f}, .Radius = 0.3f}})};
    ContactCandidates candidates{};
    const auto searched{Choose(candidates, particles)};
    EXPECT_THAT(searched.Places, ElementsAre(0, 2));
    EXPECT_THAT(searched.NearObjects, ElementsAre(0, 0));
    EXPECT_FLOAT_EQ(searched.MaxRadius, 0.3f);
    EXPECT_THAT(candidates.GetCollidingParticles(), ElementsAre(0, 2));
    EXPECT_EQ(candidates.GetSearchedParticleCount(), 2);
}

TEST(ContactCandidates, OneParticleAloneIsNotChosen) {
    const auto particles{ParticleTesting::MakeArrays({{.Position = {0.f, 0.f, 0.f}}})};
    ContactCandidates candidates{};
    EXPECT_THAT(Choose(candidates, particles).Places, IsEmpty());
    // The planes and the solids still push it.
    EXPECT_THAT(candidates.GetCollidingParticles(), ElementsAre(0));
}

TEST(ContactCandidates, TheFreePlacesAtTheEndAreNotLookedAt) {
    const auto particles{ParticleTesting::MakeArrays({{.Position = {0.f, 0.f, 0.f}}, {.Position = {1.f, 0.f, 0.f}}, {.Position = {2.f, 0.f, 0.f}}})};
    ContactCandidates candidates{};
    EXPECT_THAT(candidates.Choose(particles, 2, {}, Slack, 1.f).Places, ElementsAre(0, 1));
}

TEST(ContactCandidates, AnObjectIsChosenOnlyWhereSomethingElseComesNear) {
    // An object as long as 2 m along X, and a particle that falls onto its end.
    const auto particles{ParticleTesting::MakeArrays({{.Position = {0.f, 0.f, 0.f}, .Group = 1},
                                                      {.Position = {1.f, 0.f, 0.f}, .Group = 1},
                                                      {.Position = {2.f, 0.f, 0.f}, .Group = 1},
                                                      {.Position = {2.f, 3.f, 0.f}, .Velocity = {0.f, -4.f, 0.f}}})};
    ContactCandidates candidates{};
    const auto searched{Choose(candidates, particles)};
    EXPECT_THAT(searched.Places, ElementsAre(2, 3));
    // Each keeps its own motion.
    EXPECT_THAT(searched.Motions, ElementsAre(glm::vec3{0.f}, glm::vec3{0.f, -4.f, 0.f}));
    EXPECT_THAT(searched.NearObjects, ElementsAre(0, 0));
}

TEST(ContactCandidates, TwoObjectsNearEachOtherAreMarked) {
    const auto particles{ParticleTesting::MakeArrays({{.Position = {0.f, 0.f, 0.f}, .Group = 1},
                                                      {.Position = {0.1f, 0.f, 0.f}, .Group = 2},
                                                      {.Position = {9.f, 0.f, 0.f}, .Group = 3}})};
    ContactCandidates candidates{};
    const auto searched{Choose(candidates, particles)};
    EXPECT_THAT(searched.Places, ElementsAre(0, 1));
    EXPECT_THAT(searched.NearObjects, ElementsAre(1, 1));
}

TEST(ContactCandidates, AFixedParticleGoesWhereItIsPut) {
    const auto particles{ParticleTesting::MakeArrays({{.Position = {0.f, 0.f, 0.f}}, {.Position = {1.f, 0.f, 0.f}, .InverseMass = 0.f}})};
    const std::vector<FixedParticleMove> moves{{.Particle = 1, .Start = {1.f, 0.f, 0.f}, .Target = {1.f, 2.f, 0.f}}};
    ContactCandidates candidates{};
    EXPECT_THAT(Choose(candidates, particles, moves).Motions, ElementsAre(glm::vec3{0.f}, glm::vec3{0.f, 2.f, 0.f}));
}
