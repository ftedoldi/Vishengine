// The solver with several threads against itself with one: the same motion, to the last bit. See "Several threads" in Docs/Physics.md.

#include "Support/ParticleTesting.h"

#include "Core/ThreadPool.h"
#include "Physics/Particles/ParticleSolver.h"

#include <glm/vec3.hpp>
#include <gtest/gtest.h>

#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <random>
#include <span>
#include <tuple>
#include <vector>

namespace {

constexpr float Step{1.f / 60.f};

// Much more than what a thread takes at once, so that the loops are shared.
constexpr uint32_t FreeParticleCount{40'000};

// Particles that touch nothing, each with its own velocity. One in ten is fixed.
void AddFreeParticles(ParticleSolver& solver) {
    std::mt19937 random{7};
    std::uniform_real_distribution<float> speed{-20.f, 20.f};
    std::vector<glm::vec3> positions{};
    std::vector<float> inverseMasses{};
    for (uint32_t i{0}; i < FreeParticleCount; ++i) {
        positions.push_back(glm::vec3{0.1f * static_cast<float>(i % 200), 10.f, 0.1f * static_cast<float>(i / 200)});
        inverseMasses.push_back(i % 10 == 0 ? 0.f : 1.f);
    }
    const auto particles{solver.AddParticles(positions, inverseMasses)};
    for (uint32_t i{0}; i < particles.Count; ++i) {
        solver.SetVelocity(particles.First + i, glm::vec3{speed(random), speed(random), speed(random)});
    }
}

// A particle with a rod to each of many others.
void AddStar(ParticleSolver& solver, const uint32_t hub, const glm::vec3 position, const uint32_t rodCount) {
    for (uint32_t i{0}; i < rodCount; ++i) {
        const auto angle{0.1f * static_cast<float>(i)};
        solver.AddDistanceConstraint(hub, solver.AddParticle(position + glm::vec3{std::cos(angle), 0.01f * static_cast<float>(i), std::sin(angle)}, 0.1f));
    }
}

// Each color has more constraints than a thread takes at once: some of the same color hold onto one fixed particle, and others are
// beyond the colors.
void AddConstraints(ParticleSolver& solver) {
    ParticleTesting::AddClothGrid(solver, 45);
    AddStar(solver, solver.AddFixedParticle({20.f, 0.f, 0.f}), {20.f, 0.f, 0.f}, 1000);
    AddStar(solver, solver.AddParticle({40.f, 0.f, 0.f}, 1.f), {40.f, 0.f, 0.f}, 200);
}

struct Scene {
    const char* Name{};

    void (*Add)(ParticleSolver&){};

    int StepCount{};
};

std::array<uint32_t, 3> GetBits(const glm::vec3 value) {
    return std::bit_cast<std::array<uint32_t, 3>>(value);
}

void ExpectTheSameBits(const std::span<const glm::vec3> actual, const std::span<const glm::vec3> expected) {
    ASSERT_EQ(actual.size(), expected.size());
    for (std::size_t i{0}; i < actual.size(); ++i) {
        ASSERT_EQ(GetBits(actual[i]), GetBits(expected[i])) << "particle " << i;
    }
}

}

class ParallelParticleSolver : public testing::TestWithParam<std::tuple<Scene, std::size_t>> {};

TEST_P(ParallelParticleSolver, MovesTheParticlesAsOneThreadDoes) {
    const ParticleSolverSettings settings{.Restitution = 0.3f, .Friction = 0.5f};
    const auto& [scene, threadCount]{GetParam()};
    ThreadPool pool{threadCount};
    ParticleSolver serial{settings};
    ParticleSolver parallel{settings, &pool};
    scene.Add(serial);
    scene.Add(parallel);
    for (int step{0}; step < scene.StepCount; ++step) {
        serial.Step(Step);
        parallel.Step(Step);
        SCOPED_TRACE(step);
        ASSERT_NO_FATAL_FAILURE(ExpectTheSameBits(parallel.GetPositions(), serial.GetPositions()));
        ASSERT_NO_FATAL_FAILURE(ExpectTheSameBits(parallel.GetVelocities(), serial.GetVelocities()));
    }
}

INSTANTIATE_TEST_SUITE_P(Scenes, ParallelParticleSolver,
                         testing::Combine(testing::Values(Scene{"FreeParticles", AddFreeParticles, 10}, Scene{"Constraints", AddConstraints, 20}),
                                          testing::Values<std::size_t>(1, 2, 3, 8)),
                         [](const auto& info) { return std::format("{}With{}Threads", std::get<0>(info.param).Name, std::get<1>(info.param)); });
