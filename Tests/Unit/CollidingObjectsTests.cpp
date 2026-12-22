#include "Physics/Contacts/CollidingObjects.h"
#include "Physics/Particles/ParticleCollision.h"

#include <gtest/gtest.h>

#include <vector>

namespace {

constexpr ParticleCollision Rope{.Radius = 0.1f};
constexpr ParticleCollision Marbles{.Radius = 0.2f, .WithEachOther = true};
constexpr ParticleCollision Cloth{.SelfDistance = 0.05f};

}

TEST(CollidingObjects, ParticlesTouchWhenThereAreTwoThatMay) {
    CollidingObjects objects{};
    EXPECT_FALSE(objects.CanParticlesTouch());
    objects.Add(Rope, 10);
    EXPECT_FALSE(objects.CanParticlesTouch()) << "the particles of a rope do not touch each other";
    objects.Add(Rope, 10);
    EXPECT_TRUE(objects.CanParticlesTouch());
    objects.Remove(Rope, 10);
    EXPECT_FALSE(objects.CanParticlesTouch());
}

TEST(CollidingObjects, TheParticlesOfAnObjectTouchIfItIsToldSo) {
    CollidingObjects objects{};
    objects.Add(Marbles, 1);
    EXPECT_FALSE(objects.CanParticlesTouch()) << "one alone";
    objects.Add(Marbles, 1);
    EXPECT_TRUE(objects.CanParticlesTouch());
    EXPECT_FALSE(objects.HasGroupedParticles());

    CollidingObjects oneCloth{};
    oneCloth.Add(Cloth, 100);
    EXPECT_TRUE(oneCloth.CanParticlesTouch()) << "it does not go through itself";
}

TEST(CollidingObjects, WhatDoesNotCollideIsNotCounted) {
    CollidingObjects objects{};
    objects.Add({}, 100);
    objects.Add({}, 100);
    EXPECT_FALSE(objects.CanParticlesTouch());
    EXPECT_FALSE(objects.HasGroupedParticles());
}

TEST(CollidingObjects, TheLargestSizesAreLookedForAgainWhenTheirObjectIsRemoved) {
    CollidingObjects objects{};
    objects.Add(Rope, 1);
    objects.Add(Marbles, 1);
    objects.Add(Cloth, 1);
    const CollisionSizes sizes{objects.FindLargestSizes({}, {})};
    EXPECT_EQ(sizes.Radius, 0.2f);
    EXPECT_EQ(sizes.SelfDistance, 0.05f);

    objects.Remove(Marbles, 1);
    const std::vector radii{0.1f, 0.f, 0.f};
    const std::vector selfDistances{0.f, 0.f, 0.05f};
    EXPECT_EQ(objects.FindLargestSizes(radii, selfDistances).Radius, 0.1f);
    EXPECT_EQ(objects.FindLargestSizes(radii, selfDistances).SelfDistance, 0.05f);
}
