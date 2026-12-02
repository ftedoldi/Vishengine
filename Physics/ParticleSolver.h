#pragma once

#include <glm/vec3.hpp>

#include <cstdint>
#include <span>
#include <vector>

struct ParticleSolverSettings {
    glm::vec3 Gravity{0.f, -9.81f, 0.f};

    // In how many substeps a step is divided. More: stiffer constraints and a more accurate motion, at the cost of more work; the
    // compliance of the constraints means the same whatever the number.
    uint32_t Substeps{10};
};

// Keeps two particles at a distance: a rod, a spring, a segment of a rope or a thread of a cloth.
struct DistanceConstraint {
    uint32_t First{};

    uint32_t Second{};

    float RestLength{};

    // How soft it is, the inverse of the stiffness, in meters per newton: 0 is a rigid rod, 0.01 a spring stretched by 1 cm by a force of
    // 1 N. It does not depend on the step nor on the substeps.
    float Compliance{0.f};
};

// Moves particles linked by constraints, with XPBD (extended position based dynamics) in small steps. A step is divided into
// substeps, and in each of them:
// 1. the particles move freely, with their velocity and the gravity;
// 2. every constraint moves its particles once, as much as it needs to be satisfied, weighed by their masses and its compliance;
// 3. the velocities become what the particles really did: the free motion, plus what the constraints added to it.
// Step 3 is usually written (now - before) / substep. Here it is the velocity plus the corrections / substep, which is the same but
// precise: subtracting two nearly equal positions, and dividing by a substep of a thousandth of a second, would make the rounding of the
// positions a thousand times larger (measured: the momentum drifted by 0.1% in 3 seconds).
//
// It knows nothing about the scene: the particles are not entities, but rows of flat arrays, one for each property, addressed by their
// index. The loops then read contiguous memory, the arrays can go to the GPU as they are, and the objects of the scene that are made
// of particles keep the indices of theirs.
class ParticleSolver {
public:
    explicit ParticleSolver(const ParticleSolverSettings& settings = {});

    // mass: in kilograms, more than 0. Returns the index of the particle.
    uint32_t AddParticle(glm::vec3 position, float mass);

    // A particle that does not move, as if its mass was infinite: e.g. the point a rope hangs from.
    uint32_t AddFixedParticle(glm::vec3 position);

    // The particles must exist. Returns the index of the constraint.
    uint32_t AddDistanceConstraint(const DistanceConstraint& constraint);

    // Keeps two particles at the distance they are now.
    uint32_t AddDistanceConstraint(uint32_t first, uint32_t second, float compliance = 0.f);

    // Advances the simulation by deltaSeconds, e.g. a fixed step of FrameTime.
    void Step(float deltaSeconds);

    void SetVelocity(uint32_t particle, glm::vec3 velocity);

    [[nodiscard]] float GetDistance(uint32_t first, uint32_t second) const;

    [[nodiscard]] std::span<const glm::vec3> GetPositions() const { return _positions; }

    [[nodiscard]] std::span<const glm::vec3> GetVelocities() const { return _velocities; }

    [[nodiscard]] std::size_t GetParticleCount() const { return _positions.size(); }

    [[nodiscard]] const ParticleSolverSettings& GetSettings() const { return _settings; }

    void SetSettings(const ParticleSolverSettings& settings) { _settings = settings; }

private:
    void _integrate(float substepSeconds);

    void _solveDistanceConstraints(float substepSeconds);

    void _updateVelocities(float substepSeconds);

    ParticleSolverSettings _settings{};

    // The particles: an element of each array for each of them. Separate arrays, because the steps of a substep read different ones.
    std::vector<glm::vec3> _positions{};

    // How much the constraints moved the particles in the current substep.
    std::vector<glm::vec3> _corrections{};

    std::vector<glm::vec3> _velocities{};

    // 1 / mass: how much a particle moves when pushed. 0: it does not move. What the solver uses: never divided by.
    std::vector<float> _inverseMasses{};

    // A single array: all the fields of a constraint are always used together.
    std::vector<DistanceConstraint> _distanceConstraints{};
};
