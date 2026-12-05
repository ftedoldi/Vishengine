#include "GpuParticleSolver.h"

#include "Physics/ParticleConstants.h"
#include "Physics/TriangleBvh.h"

#include <glm/geometric.hpp>

#include <algorithm>
#include <array>
#include <bit>
#include <cassert>
#include <limits>
#include <utility>

namespace {

// As local_size_x in the shaders.
constexpr uint32_t GroupSize{64};

// Where the shaders find each buffer.
constexpr GLuint PositionBinding{0};
constexpr GLuint VelocityBinding{1};
constexpr GLuint CorrectionBinding{2};
constexpr GLuint ConstraintBinding{3};
constexpr GLuint FixedMoveBinding{4};
constexpr GLuint ColliderBinding{5};
constexpr GLuint LinkBinding{6};
constexpr GLuint HeadBinding{7};
// In the shaders of the contacts between particles, which have no constraints and no fixed particles to move.
constexpr GLuint MovedBinding{ConstraintBinding};
constexpr GLuint ContactPositionBinding{FixedMoveBinding};
// In the shader of the regions, the same.
constexpr GLuint RegionBinding{ConstraintBinding};

// The texture units of the trees of the meshes.
constexpr GLuint MeshNodeUnit{0};
constexpr GLuint MeshVertexUnit{1};

// As in ParticleCells.glsl.
constexpr uint32_t NoParticle{0xFFFFFFFF};
constexpr uint32_t LinksPerParticle{8};
constexpr uint32_t SearchesBit{0x80000000};

// The side of the regions in which the particles of the objects that are near something else are told from the others
// (ParticleRegions.glsl), in meters. A particle is looked for as far as a region and a half from where it is when the step begins:
// what goes further in a step, 90 m/s less the size of what it meets, may go through it.
// Larger: more particles look for what is not near them. Smaller: more regions for each particle to mark. Never less than two of
// the largest particle, which then marks three along each axis at the most when it is slow.
constexpr float MinRegionSize{1.f};
constexpr float RegionSizeInRadii{2.f};

// Of a MovedParticle of the shaders of the contacts (ParticleMoved.glsl): four vec4, and the 16 particles it touched.
constexpr GLsizeiptr MovedParticleBytes{4 * 16 + 16 * 4};

// Of what leaving an overlap with a plane may add to the speed of a particle (VE::Particle::LeavingSubsteps), how much leaving
// the ones with the other particles may: what the gravity gives in 4 substeps. A sphere of a pile at rest needs 1, whatever is
// above it (see ParticleContacts.glsl). Measured on a column of 6 spheres hit at 36 m/s: with a half they come back up at
// 3.9 m/s, with a quarter at 2.3, with an eighth at 1.2, but a pile of 768 then sinks into itself by a tenth of a sphere.
constexpr float LeavingShare{0.25f};

// The slots of the grid for each place of a particle: few cells share one. And the fewest there are.
constexpr uint32_t SlotsPerParticle{2};
constexpr uint32_t MinSlotCount{64};

// What the shaders read each as.
static_assert(sizeof(DistanceConstraint) == 16);

static_assert(sizeof(glm::vec4) == 16);

// Replaces what a buffer holds.
template<typename Element>
void Send(const GLuint buffer, const std::span<const Element> elements) {
    glNamedBufferData(buffer, static_cast<GLsizeiptr>(elements.size_bytes()), elements.data(), GL_DYNAMIC_DRAW);
}

// Sends the elements of a buffer of the particles from first on.
void SendParticles(const GLuint buffer, const uint32_t first, const std::span<const glm::vec4> elements) {
    glNamedBufferSubData(buffer, static_cast<GLintptr>(first * sizeof(glm::vec4)), static_cast<GLsizeiptr>(elements.size_bytes()), elements.data());
}

}

GpuParticleSolver::GpuParticleSolver(const std::filesystem::path& shadersDirectory, const ParticleSolverSettings settings)
    : _settings{settings},
      _carryShader{shadersDirectory / "ParticleCarry.glsl"},
      _anchorShader{shadersDirectory / "ParticleAnchors.glsl"},
      _integrateShader{shadersDirectory / "ParticleIntegrate.glsl"},
      _constraintShader{shadersDirectory / "ParticleConstraints.glsl"},
      _velocityShader{shadersDirectory / "ParticleVelocities.glsl"},
      _regionShader{shadersDirectory / "ParticleRegions.glsl"},
      _gridShader{shadersDirectory / "ParticleGrid.glsl"},
      _contactShader{shadersDirectory / "ParticleContacts.glsl"},
      _contactVelocityShader{shadersDirectory / "ParticleContactVelocities.glsl"} {
    static_assert(sizeof(FixedMove) == 32);
    // The buffers of the particles are made when the first ones are added. The others have a place from the start, so that they can
    // be bound when they hold nothing.
    for (auto* const buffer : {&_constraintBuffer, &_fixedMoveBuffer, &_colliderBuffer}) {
        glCreateBuffers(1, buffer);
        glNamedBufferData(*buffer, sizeof(FixedMove), nullptr, GL_DYNAMIC_DRAW);
    }
}

GpuParticleSolver::~GpuParticleSolver() {
    for (const auto buffer : {_positionBuffer, _previousPositionBuffer, _velocityBuffer, _correctionBuffer, _constraintBuffer, _drawnConstraintBuffer,
                              _fixedMoveBuffer, _colliderBuffer, _meshNodeBuffer, _meshVertexBuffer,
                              _contactPositionBuffer, _movedBuffer, _linkBuffer, _headBuffer, _regionBuffer}) {
        glDeleteBuffers(1, &buffer);
    }
    for (const auto texture : {_meshNodeTexture, _meshVertexTexture}) {
        glDeleteTextures(1, &texture);
    }
}

#pragma region Particles

ParticleRange GpuParticleSolver::AddParticles(const std::span<const glm::vec3> positions, const std::span<const float> inverseMasses, const ParticleCollision collision) {
    assert(positions.size() == inverseMasses.size() && !positions.empty() && collision.Radius >= 0.f && collision.SelfDistance >= 0.f);
    assert(!(collision.WithEachOther && collision.SelfDistance > 0.f));
    const auto count{static_cast<uint32_t>(positions.size())};
    auto first{_particleRanges.Allocate(count)};
    if (!first) {
        _growParticles(_particleRanges.GrowToFit(count));
        first = _particleRanges.Allocate(count);
    }
    const ParticleRange range{.First = *first, .Count = count};
    const auto group{collision.WithEachOther ? 0u : _nextGroup++};
    for (uint32_t i{0}; i < count; ++i) {
        assert(inverseMasses[i] >= 0.f);
        _positions[range.First + i] = positions[i];
        _inverseMasses[range.First + i] = inverseMasses[i];
        _radii[range.First + i] = collision.Radius;
        _groups[range.First + i] = group;
        _selfDistances[range.First + i] = collision.SelfDistance;
    }
    if (collision.Radius > 0.f) {
        _looseCollidingCount += collision.WithEachOther ? count : 0;
        _collidingObjectCount += collision.WithEachOther ? 0 : 1;
        _largestRadius = std::max(_largestRadius, collision.Radius);
    }
    if (collision.SelfDistance > 0.f) {
        ++_selfObjectCount;
        _largestSelfDistance = std::max(_largestSelfDistance, collision.SelfDistance);
    }
    _constraints.ForgetParticles(range);
    _uploadParticles(range);
    return range;
}

void GpuParticleSolver::RemoveParticles(const ParticleRange particles) {
    // An object: its particles collide the same way.
    if (const auto radius{_radii[particles.First]}; radius > 0.f) {
        const auto isLoose{_groups[particles.First] == 0};
        _looseCollidingCount -= isLoose ? particles.Count : 0;
        _collidingObjectCount -= isLoose ? 0 : 1;
        // An assigned number, never a computed one.
        _areLargestSizesStale = _areLargestSizesStale || radius == _largestRadius;
    }
    if (const auto selfDistance{_selfDistances[particles.First]}; selfDistance > 0.f) {
        --_selfObjectCount;
        _areLargestSizesStale = _areLargestSizesStale || selfDistance == _largestSelfDistance;
    }
    for (auto i{particles.First}; i < particles.First + particles.Count; ++i) {
        _inverseMasses[i] = 0.f;
        _radii[i] = 0.f;
        _groups[i] = 0;
        _selfDistances[i] = 0.f;
    }
    _constraints.ForgetParticles(particles);
    _uploadParticles(particles);
    _particleRanges.Free(particles.First, particles.Count);
}

#pragma endregion

#pragma region Constraints

ConstraintRange GpuParticleSolver::AddDistanceConstraints(const std::span<const DistanceConstraint> constraints) {
    _areDrawnConstraintsStale = true;
    return _constraints.Add(constraints, _inverseMasses);
}

void GpuParticleSolver::RemoveDistanceConstraints(const ConstraintRange constraints) {
    _areDrawnConstraintsStale = true;
    _constraints.Remove(constraints);
}

#pragma endregion

#pragma region Colliders

void GpuParticleSolver::SetPlanes(const std::span<const Plane> planes) {
    _planes.Set(planes);
}

void GpuParticleSolver::MovePlane(const uint32_t plane, const Plane& target) {
    _planes.Move(plane, target);
}

void GpuParticleSolver::SetSolids(const std::span<const Solid> solids) {
    _solids.Set(solids);
}

void GpuParticleSolver::MoveSolid(const uint32_t solid, const Solid& target) {
    _solids.Move(solid, target);
}

#pragma endregion

void GpuParticleSolver::Step(const float deltaSeconds) {
    _dispatchCount = 0;
    const auto particleCount{static_cast<uint32_t>(_positions.size())};
    // Where the particles are before the step, also of one that moves nothing: what is drawn between there and where they are does
    // not move either.
    if (particleCount > 0) {
        glCopyNamedBufferSubData(_positionBuffer, _previousPositionBuffer, 0, 0, static_cast<GLsizeiptr>(particleCount * sizeof(glm::vec4)));
        _arePreviousPositionsStale = true;
    }
    if (!(deltaSeconds > 0.f) || _settings.Substeps == 0) {
        return;
    }
    // Nothing to simulate, but the step is made: the planes are where they were moved to, and not on their way from where they
    // were when the particles come.
    if (particleCount == 0) {
        _planes.EndStep();
        _solids.EndStep();
        return;
    }
    if (_constraints.Sort() && !_constraints.GetSorted().empty()) {
        Send(_constraintBuffer, _constraints.GetSorted());
    }
    const auto colorStarts{_constraints.GetColorStarts()};
    const auto moveCount{static_cast<uint32_t>(_fixedMoves.size())};
    if (moveCount > 0) {
        Send<FixedMove>(_fixedMoveBuffer, _fixedMoves);
    }
    _planes.BeginStep(deltaSeconds);
    _solids.BeginStep(deltaSeconds);
    _uploadColliders();

    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, PositionBinding, _positionBuffer);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, VelocityBinding, _velocityBuffer);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, CorrectionBinding, _correctionBuffer);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, ConstraintBinding, _constraintBuffer);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, FixedMoveBinding, _fixedMoveBuffer);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, ColliderBinding, _colliderBuffer);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, LinkBinding, _linkBuffer);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, HeadBinding, _headBuffer);
    // The trees of the meshes, when a solid is one: sent by _uploadColliders() above.
    if (_meshNodeTexture != 0) {
        glBindTextureUnit(MeshNodeUnit, _meshNodeTexture);
        glBindTextureUnit(MeshVertexUnit, _meshVertexTexture);
    }

    // What is the same in every substep.
    const auto substepSeconds{deltaSeconds / static_cast<float>(_settings.Substeps)};
    const auto gravity{glm::length(_settings.Gravity)};
    const auto canParticlesTouch{CanParticlesTouch()};
    _anchorShader.UseProgram();
    _anchorShader.SetUniformUint("MoveCount", moveCount);
    _integrateShader.UseProgram();
    _integrateShader.SetUniformUint("ParticleCount", particleCount);
    _integrateShader.SetUniformVec3("Gravity", _settings.Gravity);
    _integrateShader.SetUniformFloat("SubstepSeconds", substepSeconds);
    _constraintShader.UseProgram();
    _constraintShader.SetUniformFloat("InverseSubstepSquared", 1.f / (substepSeconds * substepSeconds));
    _constraintShader.SetUniformFloat("SamePlaceDistance", VE::Particle::SamePlaceDistance);
    // The shaders that end a substep: the one of the planes alone, or the ones of the contacts between particles, with theirs.
    const auto setContacts{[&](const Shader& shader) {
        shader.UseProgram();
        shader.SetUniformUint("ParticleCount", particleCount);
        shader.SetUniformUint("PlaneCount", static_cast<uint32_t>(_planes.Get().size()));
        shader.SetUniformUint("SolidCount", static_cast<uint32_t>(_solids.Get().size()));
        shader.SetUniformFloat("SubstepSeconds", substepSeconds);
        shader.SetUniformFloat("Allowance", VE::Particle::LeavingSubsteps * gravity * substepSeconds * substepSeconds);
        shader.SetUniformFloat("RestingSpeed", VE::Particle::RestingSubsteps * gravity * substepSeconds);
        shader.SetUniformFloat("Restitution", _settings.Restitution);
        shader.SetUniformFloat("Friction", _settings.Friction);
        shader.SetUniformInt("MeshNodes", MeshNodeUnit);
        shader.SetUniformInt("MeshVertices", MeshVertexUnit);
    }};
    if (canParticlesTouch) {
        // A cell as large as the furthest that two particles touch: two of the largest, or two of an object that is kept out of
        // itself. The ones that touch a particle are in its cell, or in the ones around it.
        _findLargestSizes();
        const auto largestRadius{_largestRadius};
        const auto setGrid{[&](const Shader& shader) {
            shader.SetUniformFloat("InverseCellSize", 1.f / std::max(2.f * largestRadius, _largestSelfDistance));
            shader.SetUniformUint("SlotMask", _slotCount - 1);
            shader.SetUniformFloat("LargestRadius", largestRadius);
            shader.SetUniformFloat("SamePlaceDistance", VE::Particle::SamePlaceDistance);
            static_assert(VE::Particle::NextToEachOther == 1.001f, "as in ParticlePairs.glsl");
            static_assert(VE::Particle::SelfTravelShare == 0.2f, "as in ParticleCells.glsl");
        }};
        _gridShader.UseProgram();
        _gridShader.SetUniformUint("ParticleCount", particleCount);
        setGrid(_gridShader);
        setContacts(_contactShader);
        setGrid(_contactShader);
        _contactShader.SetUniformFloat("LeavingLimit", LeavingShare * VE::Particle::LeavingSubsteps * gravity * substepSeconds * substepSeconds);
        setContacts(_contactVelocityShader);
        setGrid(_contactVelocityShader);
        // The particles that collide with everything always look: only the ones of the objects are to be told apart.
        if (_collidingObjectCount > 0) {
            _findSearchingParticles(particleCount, deltaSeconds, largestRadius);
        }
    } else {
        setContacts(_velocityShader);
    }

    for (uint32_t substep{0}; substep < _settings.Substeps; ++substep) {
        const auto progress{static_cast<float>(substep + 1) / static_cast<float>(_settings.Substeps)};
        if (moveCount > 0) {
            _anchorShader.UseProgram();
            _anchorShader.SetUniformFloat("Progress", progress);
            _dispatch(moveCount);
        }
        // Both: each puts its own where they are in this substep.
        const auto havePlanesMoved{_planes.Advance(progress)};
        if (_solids.Advance(progress) || havePlanesMoved) {
            _uploadColliders();
        }

        _integrateShader.UseProgram();
        _dispatch(particleCount);

        _constraintShader.UseProgram();
        for (uint32_t color{0}; color < ColoredConstraints::SerialColor; ++color) {
            if (const auto count{colorStarts[color + 1] - colorStarts[color]}; count > 0) {
                _constraintShader.SetUniformUint("FirstConstraint", colorStarts[color]);
                _constraintShader.SetUniformUint("ConstraintCount", count);
                _dispatch(count);
            }
        }
        // The ones of the serial color share particles: one after the other.
        for (auto constraint{colorStarts[ColoredConstraints::SerialColor]}; constraint < colorStarts[ColoredConstraints::SerialColor + 1]; ++constraint) {
            _constraintShader.SetUniformUint("FirstConstraint", constraint);
            _constraintShader.SetUniformUint("ConstraintCount", 1);
            _dispatch(1);
        }

        if (canParticlesTouch) {
            _solveContacts(particleCount);
        } else {
            _velocityShader.UseProgram();
            _dispatch(particleCount);
        }
    }
    // What is read back, or sent, after the step sees what it wrote.
    glMemoryBarrier(GL_BUFFER_UPDATE_BARRIER_BIT);

    _planes.EndStep();
    _solids.EndStep();
    // The fixed particles that moved are where they had to go: the mirror knows it without reading them back.
    for (const auto& move : _fixedMoves) {
        _positions[move.Particle] = move.Target;
    }
    _fixedMoves.clear();
    _arePositionsStale = true;
}

#pragma region Moving particles

void GpuParticleSolver::SetVelocity(const uint32_t particle, const glm::vec3 velocity) {
    // A fixed particle stays still.
    if (_inverseMasses[particle] > 0.f) {
        const glm::vec4 velocityAndRadius{velocity, _radii[particle]};
        SendParticles(_velocityBuffer, particle, {&velocityAndRadius, 1});
    }
}

void GpuParticleSolver::MoveFixedParticle(const uint32_t particle, const glm::vec3 position) {
    assert(_inverseMasses[particle] == 0.f);
    assert(_fixedMoves.empty() || _fixedMoves.back().Particle != particle);
    // Already there: nothing to send, and no shader to run for it. (Assigned, not computed: the same place is the same number.)
    if (position != _positions[particle]) {
        _fixedMoves.push_back({.Start = _positions[particle], .Particle = particle, .Target = position});
    }
}

void GpuParticleSolver::CarryParticles(const ParticleRange particles, const glm::vec3 pivot, const glm::quat rotation, const glm::vec3 translation) {
    // The fixed ones among them are moved from where they are carried to: none is already on its way.
    assert(std::ranges::none_of(_fixedMoves, [&](const FixedMove& move) {
        return move.Particle >= particles.First && move.Particle < particles.First + particles.Count;
    }));
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, PositionBinding, _positionBuffer);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, VelocityBinding, _velocityBuffer);
    _carryShader.UseProgram();
    _carryShader.SetUniformUint("FirstParticle", particles.First);
    _carryShader.SetUniformUint("ParticleCount", particles.Count);
    _carryShader.SetUniformVec3("Pivot", pivot);
    _carryShader.SetUniformQuat("Rotation", rotation);
    _carryShader.SetUniformVec3("Translation", translation);
    _dispatch(particles.Count);
    // What is read back, or sent, afterwards sees what it wrote.
    glMemoryBarrier(GL_BUFFER_UPDATE_BARRIER_BIT);
    // The fixed ones are known here without reading them back: where they are moved from.
    for (auto i{particles.First}; i < particles.First + particles.Count; ++i) {
        if (_inverseMasses[i] == 0.f) {
            _positions[i] = pivot + rotation * (_positions[i] - pivot) + translation;
        }
    }
    _arePositionsStale = true;
}

void GpuParticleSolver::Translate(const glm::vec3 offset) {
    _planes.Translate(offset);
    _solids.Translate(offset);
    for (auto& move : _fixedMoves) {
        move.Start += offset;
        move.Target += offset;
    }
    if (_positions.empty()) {
        return;
    }
    // Moved here, where a sum of floats is the same as on the other solver, and sent back: it happens when the origin changes, not
    // at every frame.
    static_cast<void>(ReadPositions());
    _transfer.resize(_positions.size());
    for (auto i{0uz}; i < _positions.size(); ++i) {
        _positions[i] += offset;
        _transfer[i] = glm::vec4{_positions[i], _inverseMasses[i]};
    }
    SendParticles(_positionBuffer, 0, _transfer);
    static_cast<void>(ReadPreviousPositions());
    for (auto i{0uz}; i < _positions.size(); ++i) {
        _previousPositions[i] += offset;
        _transfer[i] = glm::vec4{_previousPositions[i], _inverseMasses[i]};
    }
    SendParticles(_previousPositionBuffer, 0, _transfer);
}

#pragma endregion

#pragma region Reading back

std::span<const glm::vec3> GpuParticleSolver::ReadPositions() {
    if (_arePositionsStale) {
        _transfer.resize(_positions.size());
        glGetNamedBufferSubData(_positionBuffer, 0, static_cast<GLsizeiptr>(_transfer.size() * sizeof(glm::vec4)), _transfer.data());
        std::ranges::transform(_transfer, _positions.begin(), [](const glm::vec4 positionAndWeight) { return glm::vec3{positionAndWeight}; });
        _arePositionsStale = false;
        ++_readCount;
    }
    return _positions;
}

std::span<const glm::vec3> GpuParticleSolver::ReadPreviousPositions() {
    if (_arePreviousPositionsStale) {
        _transfer.resize(_previousPositions.size());
        glGetNamedBufferSubData(_previousPositionBuffer, 0, static_cast<GLsizeiptr>(_transfer.size() * sizeof(glm::vec4)), _transfer.data());
        std::ranges::transform(_transfer, _previousPositions.begin(), [](const glm::vec4 positionAndWeight) { return glm::vec3{positionAndWeight}; });
        _arePreviousPositionsStale = false;
        ++_readCount;
    }
    return _previousPositions;
}

std::vector<glm::vec3> GpuParticleSolver::ReadVelocities() const {
    std::vector<glm::vec4> velocitiesAndRadii(_positions.size());
    if (!velocitiesAndRadii.empty()) {
        glGetNamedBufferSubData(_velocityBuffer, 0, static_cast<GLsizeiptr>(velocitiesAndRadii.size() * sizeof(glm::vec4)), velocitiesAndRadii.data());
    }
    std::vector<glm::vec3> velocities(velocitiesAndRadii.size());
    std::ranges::transform(velocitiesAndRadii, velocities.begin(), [](const glm::vec4 velocityAndRadius) { return glm::vec3{velocityAndRadius}; });
    return velocities;
}

uint32_t GpuParticleSolver::ReadSearchedParticleCount() const {
    if (!CanParticlesTouch()) {
        return 0;
    }
    std::vector<uint32_t> links(_positions.size() * LinksPerParticle);
    glGetNamedBufferSubData(_linkBuffer, 0, static_cast<GLsizeiptr>(links.size() * sizeof(uint32_t)), links.data());
    uint32_t count{0};
    for (auto particle{0uz}; particle < _positions.size(); ++particle) {
        const auto isSearched{_groups[particle] == 0 || (links[particle * LinksPerParticle] & SearchesBit) != 0};
        count += (_radii[particle] > 0.f || _selfDistances[particle] > 0.f) && isSearched ? 1 : 0;
    }
    return count;
}

#pragma endregion

#pragma region Getters

std::span<const Plane> GpuParticleSolver::GetPlanes() const {
    return _planes.Get();
}

std::span<const Solid> GpuParticleSolver::GetSolids() const {
    return _solids.Get();
}

GLuint GpuParticleSolver::GetPositionBuffer() const {
    return _positionBuffer;
}

GLuint GpuParticleSolver::GetPreviousPositionBuffer() const {
    return _previousPositionBuffer;
}

GLuint GpuParticleSolver::GetVelocityBuffer() const {
    return _velocityBuffer;
}

GLuint GpuParticleSolver::GetDrawnConstraintBuffer() {
    if (_areDrawnConstraintsStale) {
        if (_drawnConstraintBuffer == 0) {
            glCreateBuffers(1, &_drawnConstraintBuffer);
        }
        Send(_drawnConstraintBuffer, _constraints.Get());
        _areDrawnConstraintsStale = false;
    }
    return _drawnConstraintBuffer;
}

std::span<const float> GpuParticleSolver::GetRadii() const {
    return _radii;
}

std::span<const float> GpuParticleSolver::GetInverseMasses() const {
    return _inverseMasses;
}

std::span<const DistanceConstraint> GpuParticleSolver::GetDistanceConstraints() const {
    return _constraints.Get();
}

uint32_t GpuParticleSolver::GetConstraintColorCount() const {
    return _constraints.GetColorCount();
}

std::size_t GpuParticleSolver::GetParticleCount() const {
    return _positions.size();
}

const ParticleSolverSettings& GpuParticleSolver::GetSettings() const {
    return _settings;
}

uint32_t GpuParticleSolver::GetDispatchCount() const {
    return _dispatchCount;
}

bool GpuParticleSolver::CanParticlesTouch() const {
    // Two particles that collide with everything, one of them and an object, two objects, or an object that is kept out of itself.
    return _looseCollidingCount + _collidingObjectCount >= 2 || _selfObjectCount > 0;
}

uint32_t GpuParticleSolver::GetReadCount() const {
    return _readCount;
}

#pragma endregion

void GpuParticleSolver::SetSettings(const ParticleSolverSettings settings) {
    _settings = settings;
}

void GpuParticleSolver::_growParticles(const uint32_t capacity) {
    const auto oldBytes{static_cast<GLsizeiptr>(_positions.size() * sizeof(glm::vec4))};
    const auto newBytes{static_cast<GLsizeiptr>(capacity * sizeof(glm::vec4))};
    for (auto* const buffer : {&_positionBuffer, &_previousPositionBuffer, &_velocityBuffer, &_correctionBuffer}) {
        GLuint grown{};
        glCreateBuffers(1, &grown);
        glNamedBufferStorage(grown, newBytes, nullptr, GL_DYNAMIC_STORAGE_BIT);
        if (oldBytes > 0) {
            glCopyNamedBufferSubData(*buffer, grown, 0, 0, oldBytes);
        }
        // The new places: zeros, which are still, fixed particles that do not collide.
        glClearNamedBufferSubData(grown, GL_RGBA32F, oldBytes, newBytes - oldBytes, GL_RGBA, GL_FLOAT, nullptr);
        glDeleteBuffers(1, buffer);
        *buffer = grown;
    }
    // The links too: zeros, which nothing reads of a particle that does not collide.
    {
        const auto oldLinkBytes{static_cast<GLsizeiptr>(_positions.size() * LinksPerParticle * sizeof(uint32_t))};
        const auto newLinkBytes{static_cast<GLsizeiptr>(capacity * LinksPerParticle * sizeof(uint32_t))};
        GLuint grown{};
        glCreateBuffers(1, &grown);
        glNamedBufferStorage(grown, newLinkBytes, nullptr, GL_DYNAMIC_STORAGE_BIT);
        if (oldLinkBytes > 0) {
            glCopyNamedBufferSubData(_linkBuffer, grown, 0, 0, oldLinkBytes);
        }
        glClearNamedBufferSubData(grown, GL_R32UI, oldLinkBytes, newLinkBytes - oldLinkBytes, GL_RED_INTEGER, GL_UNSIGNED_INT, nullptr);
        glDeleteBuffers(1, &_linkBuffer);
        _linkBuffer = grown;
    }
    // What the contacts write from scratch in every substep: nothing to keep.
    _slotCount = std::max(std::bit_ceil(capacity * SlotsPerParticle), MinSlotCount);
    for (const auto& [buffer, bytes] : {std::pair{&_contactPositionBuffer, newBytes}, std::pair{&_movedBuffer, static_cast<GLsizeiptr>(capacity) * MovedParticleBytes},
                                       std::pair{&_headBuffer, static_cast<GLsizeiptr>(_slotCount * sizeof(uint32_t))},
                                       std::pair{&_regionBuffer, static_cast<GLsizeiptr>(_slotCount * 2 * sizeof(uint32_t))}}) {
        glDeleteBuffers(1, buffer);
        glCreateBuffers(1, buffer);
        glNamedBufferStorage(*buffer, bytes, nullptr, 0);
    }
    _positions.resize(capacity, glm::vec3{0.f});
    _previousPositions.resize(capacity, glm::vec3{0.f});
    _inverseMasses.resize(capacity, 0.f);
    _radii.resize(capacity, 0.f);
    _groups.resize(capacity, 0);
    _selfDistances.resize(capacity, 0.f);
}

void GpuParticleSolver::_uploadParticles(const ParticleRange particles) {
    _transfer.resize(particles.Count);
    for (uint32_t i{0}; i < particles.Count; ++i) {
        _transfer[i] = glm::vec4{_positions[particles.First + i], _inverseMasses[particles.First + i]};
    }
    SendParticles(_positionBuffer, particles.First, _transfer);
    // Nothing before: what is drawn between the two is where they are.
    SendParticles(_previousPositionBuffer, particles.First, _transfer);
    if (!_arePreviousPositionsStale) {
        std::ranges::copy_n(_positions.begin() + particles.First, particles.Count, _previousPositions.begin() + particles.First);
    }
    for (uint32_t i{0}; i < particles.Count; ++i) {
        _transfer[i] = glm::vec4{0.f, 0.f, 0.f, _radii[particles.First + i]};
    }
    SendParticles(_velocityBuffer, particles.First, _transfer);
    // Their group, where they are (at rest, when they are added) and how far they are kept from the others of their object, and
    // nothing of the contacts of who had these places before. The ones that are kept out of their object always look for it.
    _linkTransfer.clear();
    for (auto i{particles.First}; i < particles.First + particles.Count; ++i) {
        _linkTransfer.append_range(std::array{_groups[i] | (_selfDistances[i] > 0.f ? SearchesBit : 0u), NoParticle, 0u, 0u,
                                              std::bit_cast<uint32_t>(_positions[i].x), std::bit_cast<uint32_t>(_positions[i].y),
                                              std::bit_cast<uint32_t>(_positions[i].z), std::bit_cast<uint32_t>(_selfDistances[i])});
    }
    glNamedBufferSubData(_linkBuffer, static_cast<GLintptr>(particles.First * LinksPerParticle * sizeof(uint32_t)),
                         static_cast<GLsizeiptr>(_linkTransfer.size() * sizeof(uint32_t)), _linkTransfer.data());
}

void GpuParticleSolver::_uploadColliders() {
    const auto planes{_planes.Get()};
    const auto solids{_solids.Get()};
    if (planes.empty() && solids.empty()) {
        return;
    }
    // The planes and then the solids, as ParticleColliders.glsl reads them.
    const auto speeds{_planes.GetMotions()};
    const auto motions{_solids.GetMotions()};
    _transfer.clear();
    for (auto plane{0uz}; plane < planes.size(); ++plane) {
        _transfer.emplace_back(planes[plane].Normal, planes[plane].Distance);
        _transfer.emplace_back(speeds[plane].Gradient, speeds[plane].Offset);
    }
    for (auto solid{0uz}; solid < solids.size(); ++solid) {
        const auto& [kind, position, rotation, halfSize, shape]{solids[solid]};
        // Its kind as the number the shaders know it by.
        _transfer.emplace_back(position, static_cast<float>(std::to_underlying(kind)));
        _transfer.emplace_back(rotation.x, rotation.y, rotation.z, rotation.w);
        if (kind == SolidKind::Mesh) {
            // How large it is, and where its tree begins: a mesh without a shape is one without triangles, which stops nothing.
            static const TriangleBvh noTriangles{};
            _transfer.emplace_back(halfSize.x, static_cast<float>(_findMeshRoot(shape ? *shape : noTriangles)), 0.f, 0.f);
        } else {
            _transfer.emplace_back(halfSize, 0.f);
        }
        _transfer.emplace_back(motions[solid].Velocity, 0.f);
        _transfer.emplace_back(motions[solid].AngularVelocity, 0.f);
    }
    Send<glm::vec4>(_colliderBuffer, _transfer);
}

uint32_t GpuParticleSolver::_findMeshRoot(const TriangleBvh& shape) {
    if (const auto found{std::ranges::find(_meshRoots, &shape, &std::pair<const TriangleBvh*, uint32_t>::first)}; found != _meshRoots.end()) {
        return found->second;
    }
    // After the ones that are there: its nodes and its triangles are numbered from the first of all.
    const auto firstNode{static_cast<uint32_t>(_meshNodes.size() / 2)};
    const auto firstTriangle{static_cast<float>(_meshVertices.size() / 3)};
    for (const auto& node : shape.GetNodes()) {
        const auto isLeaf{node.Count > 0.f};
        _meshNodes.emplace_back(node.Lower, node.First + (isLeaf ? firstTriangle : static_cast<float>(firstNode)));
        _meshNodes.emplace_back(node.Upper, node.Count);
    }
    _meshVertices.append_range(shape.GetVertices());
    // A mesh without triangles: so that its root is a node, a leaf too far for anything to be near it, with a triangle that is
    // never looked at.
    if (shape.GetNodes().empty()) {
        constexpr glm::vec3 nowhere{std::numeric_limits<float>::max()};
        _meshNodes.emplace_back(nowhere, firstTriangle);
        _meshNodes.emplace_back(nowhere, 1.f);
        _meshVertices.insert(_meshVertices.end(), 3, glm::vec4{0.f});
    }
    if (_meshNodeBuffer == 0) {
        glCreateBuffers(1, &_meshNodeBuffer);
        glCreateBuffers(1, &_meshVertexBuffer);
        glCreateTextures(GL_TEXTURE_BUFFER, 1, &_meshNodeTexture);
        glCreateTextures(GL_TEXTURE_BUFFER, 1, &_meshVertexTexture);
    }
    Send<glm::vec4>(_meshNodeBuffer, _meshNodes);
    Send<glm::vec4>(_meshVertexBuffer, _meshVertices);
    glTextureBuffer(_meshNodeTexture, GL_RGBA32F, _meshNodeBuffer);
    glTextureBuffer(_meshVertexTexture, GL_RGBA32F, _meshVertexBuffer);
    _meshRoots.emplace_back(&shape, firstNode);
    return firstNode;
}

void GpuParticleSolver::_dispatch(const uint32_t count) {
    glDispatchCompute((count + GroupSize - 1) / GroupSize, 1, 1);
    // The next one reads what this one wrote.
    glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
    ++_dispatchCount;
}

void GpuParticleSolver::_solveContacts(const uint32_t particleCount) {
    // The grid, from scratch: the particles are not where they were in the substep before.
    glMemoryBarrier(GL_BUFFER_UPDATE_BARRIER_BIT);
    glClearNamedBufferData(_headBuffer, GL_R32UI, GL_RED_INTEGER, GL_UNSIGNED_INT, &NoParticle);
    _gridShader.UseProgram();
    _dispatch(particleCount);

    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, MovedBinding, _movedBuffer);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, ContactPositionBinding, _contactPositionBuffer);
    _contactShader.UseProgram();
    _contactShader.SetUniformUint("ReadCrowding", _readCrowding);
    _dispatch(particleCount);
    _contactVelocityShader.UseProgram();
    _contactVelocityShader.SetUniformUint("ReadCrowding", _readCrowding);
    _dispatch(particleCount);

    // Where the particles are is what was written, and how crowded the contacts of this substep were is what is read in the next.
    std::swap(_positionBuffer, _contactPositionBuffer);
    _readCrowding = 1 - _readCrowding;
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, PositionBinding, _positionBuffer);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, ConstraintBinding, _constraintBuffer);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, FixedMoveBinding, _fixedMoveBuffer);
}

void GpuParticleSolver::_findSearchingParticles(const uint32_t particleCount, const float deltaSeconds, const float largestRadius) {
    // No group marked any region: the smallest is the largest number, the largest is 0.
    constexpr std::array<uint32_t, 2> unmarked{0xFFFFFFFF, 0};
    glMemoryBarrier(GL_BUFFER_UPDATE_BARRIER_BIT);
    glClearNamedBufferData(_regionBuffer, GL_RG32UI, GL_RG_INTEGER, GL_UNSIGNED_INT, unmarked.data());
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, RegionBinding, _regionBuffer);
    _regionShader.UseProgram();
    _regionShader.SetUniformUint("ParticleCount", particleCount);
    _regionShader.SetUniformFloat("InverseRegionSize", 1.f / std::max(MinRegionSize, RegionSizeInRadii * largestRadius));
    _regionShader.SetUniformUint("SlotMask", _slotCount - 1);
    _regionShader.SetUniformFloat("StepSeconds", deltaSeconds);
    _regionShader.SetUniformFloat("StepSlack", glm::length(_settings.Gravity) * deltaSeconds * deltaSeconds);
    for (const auto isMarking : {true, false}) {
        _regionShader.SetBool("IsMarking", isMarking);
        _dispatch(particleCount);
    }
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, ConstraintBinding, _constraintBuffer);
}

void GpuParticleSolver::_findLargestSizes() {
    if (_areLargestSizesStale) {
        // 0 for the free places.
        _largestRadius = _radii.empty() ? 0.f : std::ranges::max(_radii);
        _largestSelfDistance = _selfDistances.empty() ? 0.f : std::ranges::max(_selfDistances);
        _areLargestSizesStale = false;
    }
}
