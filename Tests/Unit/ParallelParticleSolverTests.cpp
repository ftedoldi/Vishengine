// The solver with several threads against itself with one: the same motion, to the last bit. See "Several threads" in Docs/Physics.md.

#include "Support/ParticleTesting.h"

#include "Core/ThreadPool.h"
#include "DataStructures/Plane.h"
#include "Physics/Particles/ParticleCollision.h"
#include "Physics/Particles/ParticleSolver.h"

#include <glm/vec3.hpp>
#include <gtest/gtest.h>

#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <random>
#include <span>
#include <vector>

namespace {

constexpr float Step{1.f / 60.f};

constexpr int StepCount{10};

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

// Every stage of a step has something to do: free particles, spheres in a heap, an object that is kept out of itself.
void AddScene(ParticleSolver& solver) {
    solver.SetPlanes(std::vector{Plane{.Normal = glm::vec3{0.f, 1.f, 0.f}, .Distance = 0.f}});
    AddFreeParticles(solver);
    static_cast<void>(ParticleTesting::AddUnevenBlock(solver, {4, 4, 4}));
    const auto layers{ParticleTesting::AddTwoLayers(solver, 3.f, 3.1f, 10, {.Radius = 0.02f, .SelfDistance = 0.05f})};
    for (uint32_t i{1}; i < layers.Count; ++i) {
        solver.AddDistanceConstraint(layers.First + i - 1, layers.First + i);
    }
}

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

class ParallelParticleSolver : public testing::TestWithParam<std::size_t> {};

TEST_P(ParallelParticleSolver, MovesTheParticlesAsOneThreadDoes) {
    const ParticleSolverSettings settings{.Restitution = 0.3f, .Friction = 0.5f};
    ThreadPool pool{GetParam()};
    ParticleSolver serial{settings};
    ParticleSolver parallel{settings, &pool};
    AddScene(serial);
    AddScene(parallel);
    for (int step{0}; step < StepCount; ++step) {
        serial.Step(Step);
        parallel.Step(Step);
        SCOPED_TRACE(step);
        ASSERT_NO_FATAL_FAILURE(ExpectTheSameBits(parallel.GetPositions(), serial.GetPositions()));
        ASSERT_NO_FATAL_FAILURE(ExpectTheSameBits(parallel.GetVelocities(), serial.GetVelocities()));
    }
}

INSTANTIATE_TEST_SUITE_P(Threads, ParallelParticleSolver, testing::Values<std::size_t>(1, 2, 3, 8));
