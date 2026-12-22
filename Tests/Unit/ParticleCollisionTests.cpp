#include "Physics/Particles/ParticleCollision.h"

#include <gtest/gtest.h>

TEST(ParticleCollision, WhatTheObjectsAskForIsValid) {
    EXPECT_TRUE(ParticleCollision{}.IsValid()) << "it does not collide";
    EXPECT_TRUE((ParticleCollision{.Radius = 0.1f}.IsValid())) << "a rope";
    EXPECT_TRUE((ParticleCollision{.Radius = 0.1f, .WithEachOther = true}.IsValid())) << "a block of marbles";
    EXPECT_TRUE((ParticleCollision{.Radius = 0.02f, .SelfDistance = 0.05f}.IsValid())) << "a cloth that does not go through itself";
}

TEST(ParticleCollision, NegativeSizesAndTwoWaysToTouchTheOwnObjectAreNot) {
    EXPECT_FALSE((ParticleCollision{.Radius = -0.1f}.IsValid()));
    EXPECT_FALSE((ParticleCollision{.SelfDistance = -0.1f}.IsValid()));
    EXPECT_FALSE((ParticleCollision{.Radius = 0.1f, .WithEachOther = true, .SelfDistance = 0.05f}.IsValid()));
}
