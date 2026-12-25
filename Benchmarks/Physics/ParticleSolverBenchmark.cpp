// How long a step of the ParticleSolver takes, alone: no window, no rendering, no entities. To compare the solver before and after a
// change: the scenes are the same at every run, and so is what happens in them.
// Run it in Release, with the sizes to try: VishenginePhysicsBenchmarks 10 20 (the default). For each size, three scenes:
// - free: 8 x size^3 particles that touch nothing fall: only the loops over the particles have something to do;
// - pile: size^3 spheres that collide with everything fall on the floor, land and come to rest;
// - cloths: size cloths of size x size particles, each kept out of itself, fall one after the other on a pile of size^3 spheres.
// For each scene, with one thread and with the ones that the engine uses: the median and the slowest step, in milliseconds. Then the
// contact pairs of the last step.

#include "DataStructures/Plane.h"
#include "Physics/Constraints/DistanceConstraint.h"
#include "Physics/Particles/ParticleCollision.h"
#include "Physics/Particles/ParticleSolver.h"
#include "Threading/ThreadPool.h"

#include <glm/geometric.hpp>
#include <glm/vec3.hpp>

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <vector>

namespace {

using Clock = std::chrono::steady_clock;

// 5 seconds at 60 steps a second: they fall, land, and rest.
constexpr float StepSeconds{1.f / 60.f};

constexpr int StepCount{300};

// Of the spheres of the piles. They start a little further apart than they touch.
constexpr float SphereRadius{0.05f};

constexpr float SphereSpacing{2.1f * SphereRadius};

constexpr float SphereInverseMass{10.f};

constexpr ParticleCollision SphereCollision{.Radius = SphereRadius, .WithEachOther = true};

// Of the cloths: 10 cm between two particles next to each other, 10 g each, 2 cm thick, kept 5 cm out of themselves.
constexpr float ClothSpacing{0.1f};

constexpr float ClothInverseMass{100.f};

constexpr ParticleCollision ClothCollision{.Radius = 0.02f, .SelfDistance = 0.05f};

// How far above each other the cloths start.
constexpr float ClothGap{0.3f};

constexpr Plane Floor{.Normal = glm::vec3{0.f, 1.f, 0.f}, .Distance = 0.f};

struct Result {
    double MedianMilliseconds{};

    double SlowestMilliseconds{};

    std::size_t CandidatePairs{};
};

// A block of side^3 particles, its lowest corner at corner.
void AddBlock(ParticleSolver& solver, const uint32_t side, const glm::vec3 corner, const ParticleCollision collision) {
    std::vector<glm::vec3> positions{};
    for (uint32_t x{0}; x < side; ++x) {
        for (uint32_t y{0}; y < side; ++y) {
            for (uint32_t z{0}; z < side; ++z) {
                positions.push_back(corner + SphereSpacing * glm::vec3{static_cast<float>(x), static_cast<float>(y), static_cast<float>(z)});
            }
        }
    }
    static_cast<void>(solver.AddParticles(positions, std::vector(positions.size(), SphereInverseMass), collision));
}

// A flat square cloth of side x side particles, linked as the one of the tests (AddClothGrid in ParticleTesting): along its sides,
// along the two diagonals of each square, and each with the second next one along the sides. Nothing holds it.
void AddCloth(ParticleSolver& solver, const uint32_t side, const glm::vec3 corner) {
    std::vector<glm::vec3> positions{};
    for (uint32_t row{0}; row < side; ++row) {
        for (uint32_t column{0}; column < side; ++column) {
            positions.push_back(corner + ClothSpacing * glm::vec3{static_cast<float>(column), 0.f, static_cast<float>(row)});
        }
    }
    const auto particles{solver.AddParticles(positions, std::vector(positions.size(), ClothInverseMass), ClothCollision)};
    std::vector<DistanceConstraint> constraints{};
    const auto link{[&](const uint32_t row, const uint32_t column, const uint32_t otherRow, const uint32_t otherColumn) {
        if (otherRow < side && otherColumn < side) {
            const auto first{row * side + column};
            const auto second{otherRow * side + otherColumn};
            constraints.push_back({.First = particles.First + first, .Second = particles.First + second,
                                   .RestLength = glm::distance(positions[first], positions[second])});
        }
    }};
    for (uint32_t row{0}; row < side; ++row) {
        for (uint32_t column{0}; column < side; ++column) {
            link(row, column, row, column + 1);
            link(row, column, row + 1, column);
            link(row, column, row + 1, column + 1);
            link(row, column + 1, row + 1, column);
            link(row, column, row, column + 2);
            link(row, column, row + 2, column);
        }
    }
    static_cast<void>(solver.AddDistanceConstraints(constraints));
}

Result Measure(ParticleSolver& solver) {
    std::vector<double> steps{};
    for (int step{0}; step < StepCount; ++step) {
        const auto start{Clock::now()};
        solver.Step(StepSeconds);
        steps.push_back(std::chrono::duration<double, std::milli>(Clock::now() - start).count());
    }
    Result result{.SlowestMilliseconds = std::ranges::max(steps), .CandidatePairs = solver.GetCandidatePairCount()};
    const auto middle{steps.begin() + static_cast<std::ptrdiff_t>(steps.size() / 2)};
    std::ranges::nth_element(steps, middle);
    result.MedianMilliseconds = *middle;
    return result;
}

void AddFreeParticles(ParticleSolver& solver, const uint32_t size) {
    AddBlock(solver, 2 * size, glm::vec3{0.f}, {});
}

void AddPile(ParticleSolver& solver, const uint32_t size) {
    solver.SetPlanes(std::vector{Floor});
    AddBlock(solver, size, glm::vec3{0.f, 0.5f, 0.f}, SphereCollision);
}

void AddClothsOnPile(ParticleSolver& solver, const uint32_t size) {
    solver.SetPlanes(std::vector{Floor});
    AddBlock(solver, size, glm::vec3{0.f, SphereRadius, 0.f}, SphereCollision);
    const auto pileTop{SphereRadius + static_cast<float>(size) * SphereSpacing};
    for (uint32_t cloth{0}; cloth < size; ++cloth) {
        AddCloth(solver, size, glm::vec3{0.f, pileTop + ClothGap * static_cast<float>(cloth + 1), 0.f});
    }
}

// Both start from the same scene, so that what happens in it is the same.
void Compare(const char* const scene, void (*const addScene)(ParticleSolver&, uint32_t), const uint32_t size, ThreadPool& threadPool) {
    ParticleSolver serial{};
    addScene(serial, size);
    const auto one{Measure(serial)};
    ParticleSolver parallel{{}, &threadPool};
    addScene(parallel, size);
    const auto several{Measure(parallel)};
    std::printf("  %-8s %10zu %10.3f %10.3f %10.3f %10.3f %10zu\n", scene, serial.GetUsedParticleEnd(), one.MedianMilliseconds, one.SlowestMilliseconds,
                several.MedianMilliseconds, several.SlowestMilliseconds, one.CandidatePairs);
    std::fflush(stdout);
}

}

int main(const int argc, char** argv) {
    std::vector<uint32_t> sizes{};
    for (int i{1}; i < argc; ++i) {
        sizes.push_back(static_cast<uint32_t>(std::strtoul(argv[i], nullptr, 10)));
    }
    if (sizes.empty()) {
        sizes = {10, 20};
    }

    ThreadPool threadPool{};
    for (const auto size : sizes) {
        std::printf("size %u, 1 thread and then %zu\n", size, threadPool.GetThreadCount());
        std::printf("  %-8s %10s %10s %10s %10s %10s %10s\n", "", "particles", "median ms", "slowest ms", "median ms", "slowest ms", "pairs");
        Compare("free", AddFreeParticles, size, threadPool);
        Compare("pile", AddPile, size, threadPool);
        Compare("cloths", AddClothsOnPile, size, threadPool);
    }
    return 0;
}
