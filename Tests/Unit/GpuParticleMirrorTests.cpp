#include "Physics/Gpu/GpuParticleMirror.h"
#include "Physics/Particles/ParticleCollision.h"
#include "Physics/Particles/ParticleRange.h"
#include "Shaders/GlslShaders/Particles/GpuParticleConstants.h"

#include <gtest/gtest.h>

#include <array>
#include <bit>
#include <cstdint>

using VE::GpuParticle::GroupOffset;
using VE::GpuParticle::NextInSlotOffset;
using VE::GpuParticle::RestPositionOffset;
using VE::GpuParticle::SelfDistanceOffset;
using VE::GpuParticle::ContactDataSize;
using VE::GpuParticle::NoParticle;
using VE::GpuParticle::CandidateBit;

namespace {

constexpr ParticleRange Pair{.First = 1, .Count = 2};
constexpr std::array Positions{glm::vec3{1.f, 2.f, 3.f}, glm::vec3{4.f, 5.f, 6.f}};
constexpr std::array InverseMasses{0.f, 0.5f};

GpuParticleMirror MakeMirror(const ParticleCollision collision, const uint32_t group) {
    GpuParticleMirror mirror{};
    mirror.Grow(4);
    mirror.Add(Pair, Positions, InverseMasses, collision, group);
    return mirror;
}

}

TEST(GpuParticleMirror, PacksThePlaceTheWeightAndTheRadius) {
    const GpuParticleMirror mirror{MakeMirror({.Radius = 0.1f}, 7)};
    EXPECT_EQ(mirror.PackPositions(Pair), (std::vector{glm::vec4{1.f, 2.f, 3.f, 0.f}, glm::vec4{4.f, 5.f, 6.f, 0.5f}}));
    EXPECT_EQ(mirror.PackPreviousPositions(Pair), mirror.PackPositions(Pair)) << "it was nowhere else";
    EXPECT_EQ(mirror.PackStillVelocities(Pair), (std::vector(2, glm::vec4{0.f, 0.f, 0.f, 0.1f})));
}

TEST(GpuParticleMirror, PacksTheContactDataAsTheShadersReadIt) {
    const auto contactData{MakeMirror({.Radius = 0.1f}, 7).PackContactData(Pair)};
    ASSERT_EQ(contactData.size(), 2 * ContactDataSize);
    EXPECT_EQ(contactData[GroupOffset], 7u);
    EXPECT_EQ(contactData[NextInSlotOffset], NoParticle);
    EXPECT_EQ(std::bit_cast<float>(contactData[ContactDataSize + RestPositionOffset]), 4.f);

    const auto selfData{MakeMirror({.SelfDistance = 0.2f}, 7).PackContactData(Pair)};
    EXPECT_EQ(selfData[GroupOffset], 7u | CandidateBit) << "it always looks for the others of its object";
    EXPECT_EQ(std::bit_cast<float>(selfData[SelfDistanceOffset]), 0.2f);
}

TEST(GpuParticleMirror, ARemovedObjectLeavesFixedParticlesThatDoNotCollide) {
    GpuParticleMirror mirror{MakeMirror({.Radius = 0.1f, .SelfDistance = 0.2f}, 7)};
    mirror.Remove(Pair);
    EXPECT_EQ(mirror.GetInverseMasses()[2], 0.f);
    EXPECT_EQ(mirror.GetRadii()[2], 0.f);
    EXPECT_EQ(mirror.GetGroups()[2], 0u);
    EXPECT_EQ(mirror.GetSelfDistances()[2], 0.f);
}

TEST(GpuParticleMirror, TranslatesWhereTheParticlesAreAndWhereTheyWere) {
    GpuParticleMirror mirror{MakeMirror({}, 0)};
    mirror.SetPosition(1, glm::vec3{0.f});
    mirror.Translate({1.f, 0.f, 0.f});
    EXPECT_EQ(mirror.GetPositions()[1], (glm::vec3{1.f, 0.f, 0.f}));
    EXPECT_EQ(mirror.GetPreviousPositions()[1], (glm::vec3{2.f, 2.f, 3.f}));
}
