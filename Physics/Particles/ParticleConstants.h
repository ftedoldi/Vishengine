#pragma once

// Shared by both solvers, the shaders (a GLSL copy names its constant here), PhysicsSystem and the tests. See Docs/Physics.md.
namespace VE::Particle {

// Closer than this, two particles have no direction to be pushed apart along.
constexpr float SamePlaceDistance{1e-9f};

// Leaving an old overlap may add as much speed as the gravity gives in these many substeps.
constexpr float LeavingSubsteps{16.f};

// Impacts slower than what the gravity adds in these many substeps do not bounce.
constexpr float RestingSubsteps{2.f};

// At rest, in units of SelfDistance: no further than this, two particles of a self object are next to each other.
constexpr float NextToEachOther{1.001f};

// How far a particle of a self object goes in a substep at most, of its SelfDistance (Mueller, Ten Minute Physics 15).
constexpr float SelfTravelShare{0.2f};

}
