// The particles that the descriptions of the objects ask for, before any solver has them.

#include "Support/GlmTesting.h"

#include "Components/Physics/Cloth.h"
#include "Components/Physics/LooseParticles.h"
#include "Components/Physics/Rope.h"
#include "Coordinates/Transform.h"
#include "Core/Physics/ParticleShapes.h"

#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <gtest/gtest.h>

#include <algorithm>
#include <numeric>

TEST(ParticleShapes, ARopeHangsFromItsFirstParticleAndTheOthersShareItsMass) {
    const auto shape{VE::ParticleShapes::Make(Rope{.Length = 2.f, .Segments = 4, .Mass = 1.f, .Radius = 0.1f, .CollidesWithItself = true})};
    ASSERT_TRUE(shape);
    ASSERT_EQ(shape->Positions.size(), 5u);
    EXPECT_VEC3_NEAR(shape->Positions.back(), glm::vec3(2.f, 0.f, 0.f), 1e-6f);
    EXPECT_EQ(shape->InverseMasses.front(), 0.f);
    auto mass{0.f};
    for (auto i{1uz}; i < shape->InverseMasses.size(); ++i) {
        mass += 1.f / shape->InverseMasses[i];
    }
    EXPECT_NEAR(mass, 1.f, 1e-6f);
    ASSERT_EQ(shape->Constraints.size(), 4u);
    EXPECT_NEAR(shape->Constraints.front().RestLength, 0.5f, 1e-6f);
    EXPECT_EQ(shape->Collision.Radius, 0.1f);
    EXPECT_NEAR(shape->Collision.SelfDistance, 0.5f, 1e-6f);
}

TEST(ParticleShapes, TheConstraintsOfAClothAreAsLongAsItsParticlesAreApart) {
    const auto shape{VE::ParticleShapes::Make(Cloth{.Size = {2.f, 3.f}, .Segments = {4, 5}, .Pins = ClothPins::Corners})};
    ASSERT_TRUE(shape);
    ASSERT_EQ(shape->Positions.size(), 5u * 6u);
    EXPECT_EQ(std::ranges::count(shape->InverseMasses, 0.f), 2);
    EXPECT_EQ(shape->InverseMasses[0], 0.f);
    EXPECT_EQ(shape->InverseMasses[4], 0.f);
    for (const auto& [first, second, restLength, _] : shape->Constraints) {
        ASSERT_LT(std::max(first, second), shape->Positions.size());
        EXPECT_NEAR(glm::distance(shape->Positions[first], shape->Positions[second]), restLength, 1e-6f);
    }
}

TEST(ParticleShapes, LooseParticlesAreAroundTheirEntityAndDoNotTouch) {
    const auto shape{VE::ParticleShapes::Make(LooseParticles{.Counts = {3, 2, 1}, .Radius = 0.1f, .Mass = 0.5f})};
    ASSERT_TRUE(shape);
    ASSERT_EQ(shape->Positions.size(), 6u);
    EXPECT_TRUE(shape->Constraints.empty());
    EXPECT_TRUE(shape->Collision.WithEachOther);
    EXPECT_VEC3_NEAR(std::accumulate(shape->Positions.begin(), shape->Positions.end(), glm::vec3{0.f}), glm::vec3(0.f), 1e-5f);
    for (auto i{0uz}; i < shape->Positions.size(); ++i) {
        for (auto j{i + 1}; j < shape->Positions.size(); ++j) {
            EXPECT_GT(glm::distance(shape->Positions[i], shape->Positions[j]), 0.2f);
        }
    }
}

TEST(ParticleShapes, WhatCannotBeMadeIsNothing) {
    EXPECT_FALSE(VE::ParticleShapes::Make(Rope{.Segments = 0}));
    EXPECT_FALSE(VE::ParticleShapes::Make(Rope{.Mass = 0.f}));
    EXPECT_FALSE(VE::ParticleShapes::Make(Cloth{.Size = {0.f, 1.f}}));
    EXPECT_FALSE(VE::ParticleShapes::Make(Cloth{.Segments = {3, 0}}));
    EXPECT_FALSE(VE::ParticleShapes::Make(LooseParticles{.Counts = {1, 0, 1}}));
    EXPECT_FALSE(VE::ParticleShapes::Make(LooseParticles{.Radius = 0.f}));
}

TEST(ParticleShapes, InASolverTheyAreWhereTheEntityIsAndAsLargeAsTheyAreMade) {
    const auto shape{VE::ParticleShapes::Make(Rope{.Length = 1.f, .Segments = 1})};
    ASSERT_TRUE(shape);
    // Turned towards Z, and ten times as large, which does not count.
    const Transform world{{5.f, 0.f, 0.f}, glm::angleAxis(glm::radians(-90.f), glm::vec3{0.f, 1.f, 0.f}), 10.f};
    const auto positions{VE::ParticleShapes::PlaceParticles(*shape, world, {1.f, 0.f, 0.f})};
    ASSERT_EQ(positions.size(), 2u);
    EXPECT_VEC3_NEAR(positions[0], glm::vec3(4.f, 0.f, 0.f), 1e-6f);
    EXPECT_VEC3_NEAR(positions[1], glm::vec3(4.f, 0.f, 1.f), 1e-6f);

    const auto constraints{VE::ParticleShapes::LinkParticles(*shape, 7)};
    ASSERT_EQ(constraints.size(), 1u);
    EXPECT_EQ(constraints[0].First, 7u);
    EXPECT_EQ(constraints[0].Second, 8u);
}
