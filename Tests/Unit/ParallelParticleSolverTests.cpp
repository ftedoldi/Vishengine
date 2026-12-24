// The solver with several threads against itself with one: the same motion, to the last bit. See "Several threads" in Docs/Physics.md.

#include "Support/ParticleTesting.h"

#include "DataStructures/Plane.h"
#include "Physics/Colliders/Solid.h"
#include "Physics/Colliders/TriangleBvh.h"
#include "Physics/Particles/ParticleSolver.h"
#include "Physics/Particles/ParticleSolverSettings.h"
#include "Threading/ThreadPool.h"

#include <glm/geometric.hpp>
#include <glm/vec2.hpp>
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
        const auto row{i / 200};
        positions.emplace_back(0.1f * static_cast<float>(i % 200), 10.f, 0.1f * static_cast<float>(row));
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

// A carpet of spheres, which do not touch each other, falls on two planes and on a solid of each shape. One of the solids rises.
void AddCarpetOverColliders(ParticleSolver& solver) {
    static const TriangleBvh Roof{std::vector<glm::vec3>{{0.f, 0.f, -1.f}, {0.f, 0.f, 1.f}, {1.f, 0.5f, 0.f}}, std::vector<uint32_t>{0, 1, 2}};
    constexpr uint32_t side{45};
    std::vector<glm::vec3> positions{};
    for (uint32_t i{0}; i < side * side; ++i) {
        const auto row{i / side};
        positions.emplace_back(0.1f * static_cast<float>(row), 0.85f + 0.001f * static_cast<float>(i % 7), 0.1f * static_cast<float>(i % side));
    }
    static_cast<void>(solver.AddParticles(positions, std::vector(positions.size(), 10.f), {.Radius = 0.05f}));
    solver.SetPlanes(std::vector{ParticleTesting::Slope(5.f), Plane{.Normal = {1.f, 0.f, 0.f}, .Distance = -0.1f}});
    const Solid lift{.Shape = SolidBox{.HalfExtents = glm::vec3{0.5f}}, .Position = {1.f, 0.2f, 1.f}};
    solver.SetSolids(std::vector{lift, Solid{.Shape = SolidSphere{.Radius = 0.7f}, .Position = {3.f, 0.f, 2.f}},
                                 Solid{.Shape = SolidCapsule{.Radius = 0.3f, .HalfLength = 1.f}, .Position = {4.5f, 0.3f, 4.f}},
                                 Solid{.Shape = SolidMesh{.Scale = glm::vec3{1.f}, .Triangles = &Roof}, .Position = {2.f, 0.3f, 4.5f}}});
    solver.MoveSolid(0, {.Shape = lift.Shape, .Position = lift.Position + glm::vec3{0.f, 0.3f, 0.f}});
}

// Spheres land at 8 m/s, with cloths that are kept out of themselves right above them: what is stopped stops what is behind it, and
// the particles go through several cells in a step.
void AddFastLanding(ParticleSolver& solver) {
    solver.SetPlanes(std::vector{Plane{.Normal = glm::vec3{0.f, 1.f, 0.f}, .Distance = 0.f}});
    solver.SetSolids(std::vector{Solid{.Shape = SolidSphere{.Radius = 0.3f}, .Position = {1.f, 0.f, 1.f}}});
    const auto spheres{ParticleTesting::AddUnevenBlock(solver, {8, 8, 8})};
    for (uint32_t cloth{0}; cloth < 3; ++cloth) {
        ParticleTesting::AddClothGrid(solver, 15, {0.1f, 2.f + 0.05f * static_cast<float>(cloth), 0.1f}, {.Radius = 0.02f, .SelfDistance = 0.05f});
    }
    for (uint32_t i{0}; i < spheres.Count + 3 * 15 * 15; ++i) {
        solver.SetVelocity(spheres.First + i, {0.f, -8.f, 0.f});
    }
}

// Small spheres fall on a large one that falls too, and on a fixed one: each of the two touches many at once. The first has more
// pairs than there are colors, the second is in many pairs of the same color.
void AddCrowdedSpheres(ParticleSolver& solver) {
    constexpr uint32_t side{40};
    for (const auto isFixed : {false, true}) {
        const glm::vec3 center{isFixed ? 10.f : 0.f, 0.f, 0.f};
        static_cast<void>(isFixed ? solver.AddFixedParticle(center, 3.f) : solver.AddParticle(center, 1000.f, 3.f));
        for (uint32_t i{0}; i < side * side; ++i) {
            const glm::vec2 offset{0.11f * (glm::vec2{i / side, i % side} - 0.5f * static_cast<float>(side))};
            const auto height{std::sqrt(3.1f * 3.1f - glm::dot(offset, offset))};
            solver.SetVelocity(solver.AddParticle(center + glm::vec3{offset.x, height, offset.y}, 0.1f, 0.05f), {0.f, -3.f, 0.f});
        }
    }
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
                         testing::Combine(testing::Values(Scene{"FreeParticles", AddFreeParticles, 10}, Scene{"Constraints", AddConstraints, 20},
                                                          Scene{"CarpetOverColliders", AddCarpetOverColliders, 20}, Scene{"FastLanding", AddFastLanding, 15},
                                                          Scene{"CrowdedSpheres", AddCrowdedSpheres, 15}),
                                          testing::Values<std::size_t>(1, 2, 3, 8)),
                         [](const auto& info) { return std::format("{}With{}Threads", std::get<0>(info.param).Name, std::get<1>(info.param)); });
