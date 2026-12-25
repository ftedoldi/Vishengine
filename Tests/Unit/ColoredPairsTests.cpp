#include "Physics/Constraints/ConstraintConstants.h"
#include "Physics/Contacts/ColoredPairs.h"
#include "Physics/Contacts/CandidateContacts.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <random>
#include <set>
#include <span>
#include <tuple>
#include <vector>

namespace {

using VE::Constraint::SerialColor;

std::tuple<uint32_t, uint32_t, float> Key(const CandidatePair& pair) {
    return {pair.First, pair.Second, pair.Distance};
}

void ExpectThatNoColorMovesAParticleTwice(const ColoredPairs& pairs, const std::span<const float> inverseMasses) {
    for (uint32_t color{0}; color < SerialColor; ++color) {
        std::set<uint32_t> moved{};
        for (const auto& [first, second, distance] : pairs.GetColor(color)) {
            EXPECT_TRUE(inverseMasses[first] == 0.f || moved.insert(first).second) << "particle " << first << ", color " << color;
            EXPECT_TRUE(inverseMasses[second] == 0.f || moved.insert(second).second) << "particle " << second << ", color " << color;
        }
    }
}

}

TEST(ColoredPairs, WithoutPairsThereAreNoColors) {
    ColoredPairs pairs{};
    EXPECT_EQ(pairs.GetColorCount(), 0u);
    pairs.Set({}, {});
    EXPECT_EQ(pairs.GetColorCount(), 0u);
    EXPECT_TRUE(pairs.GetColor(0).empty());
}

TEST(ColoredPairs, KeepAllThePairsAndNoColorMovesAParticleTwice) {
    constexpr uint32_t particleCount{200};
    std::mt19937 random{3};
    std::uniform_int_distribution<uint32_t> anyParticle{0, particleCount - 1};
    // One in five is fixed.
    std::vector<float> inverseMasses(particleCount, 1.f);
    for (uint32_t i{0}; i < particleCount; i += 5) {
        inverseMasses[i] = 0.f;
    }
    std::vector<CandidatePair> pairs{};
    while (pairs.size() < 1000) {
        const auto first{anyParticle(random)};
        const auto second{anyParticle(random)};
        if (first != second && inverseMasses[first] + inverseMasses[second] > 0.f) {
            pairs.push_back({.First = first, .Second = second, .Distance = static_cast<float>(pairs.size())});
        }
    }
    ColoredPairs colored{};
    colored.Set(pairs, inverseMasses);

    std::vector<CandidatePair> all{};
    for (uint32_t color{0}; color < colored.GetColorCount(); ++color) {
        const auto ofColor{colored.GetColor(color)};
        EXPECT_FALSE(ofColor.empty()) << "color " << color;
        // They stay in the order they had.
        EXPECT_TRUE(std::ranges::is_sorted(ofColor, {}, &CandidatePair::Distance));
        all.insert(all.end(), ofColor.begin(), ofColor.end());
    }
    std::ranges::sort(all, {}, &CandidatePair::Distance);
    EXPECT_TRUE(std::ranges::equal(all, pairs, {}, Key, Key));
    ExpectThatNoColorMovesAParticleTwice(colored, inverseMasses);
}

TEST(ColoredPairs, AFixedParticleTakesNoColor) {
    std::vector<CandidatePair> pairs{};
    for (uint32_t i{1}; i <= 100; ++i) {
        pairs.push_back({.First = 0, .Second = i});
    }
    std::vector<float> inverseMasses(101, 1.f);
    inverseMasses[0] = 0.f;
    ColoredPairs colored{};
    colored.Set(pairs, inverseMasses);
    EXPECT_EQ(colored.GetColorCount(), 1u);
    EXPECT_EQ(colored.GetColor(0).size(), 100u);
}

TEST(ColoredPairs, WhatFindsNoColorIsSerial) {
    std::vector<CandidatePair> pairs{};
    for (uint32_t i{1}; i <= 100; ++i) {
        pairs.push_back({.First = 0, .Second = i});
    }
    const std::vector<float> inverseMasses(101, 1.f);
    ColoredPairs colored{};
    colored.Set(pairs, inverseMasses);
    EXPECT_EQ(colored.GetColorCount(), VE::Constraint::ColorCount);
    EXPECT_EQ(colored.GetColor(SerialColor).size(), 100u - SerialColor);
    ExpectThatNoColorMovesAParticleTwice(colored, inverseMasses);
}

TEST(ColoredPairs, ThePairsOfBeforeAreForgotten) {
    const std::vector<float> inverseMasses(3, 1.f);
    ColoredPairs colored{};
    colored.Set(std::vector{CandidatePair{.First = 0, .Second = 1}, CandidatePair{.First = 1, .Second = 2}}, inverseMasses);
    EXPECT_EQ(colored.GetColorCount(), 2u);
    colored.Set(std::vector{CandidatePair{.First = 1, .Second = 2}}, inverseMasses);
    EXPECT_EQ(colored.GetColorCount(), 1u);
    ASSERT_EQ(colored.GetColor(0).size(), 1u);
    EXPECT_EQ(colored.GetColor(0).front().Second, 2u);
}
