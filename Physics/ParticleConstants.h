#pragma once

// The constants of the contacts of the particles that more than one place needs: both solvers, the shaders of the one on the GPU
// (where a GLSL copy names its constant here), PhysicsSystem and the tests.
namespace VE::Particle {

// Two particles closer than this are in the same place: there is no direction to push them apart along. Far below any rest length,
// above the lengths whose direction is only rounding.
constexpr float SamePlaceDistance{1e-9f};

// Leaving an overlap that was already there may add as much speed as the gravity gives in these many substeps: 0.26 m/s with 10
// substeps. Some of it is needed: the spheres of a pile at rest overlap a little, the more the taller the pile, because each contact
// is solved once in a substep, and what holds them up is the push out of that overlap. Measured on a column of 20 spheres: with none
// it sinks into itself by 43 cm, with 16 by 7 mm. More is not: with 60 the spheres of that column, hit at 35 m/s, come back up
// at 1.8 m/s, with 250 at 14 m/s, and with no limit they never stop.
constexpr float LeavingSubsteps{16.f};

// Impacts slower than what the gravity adds in these many substeps do not bounce. Otherwise a particle at rest on the floor, which
// the gravity pushes into it at every substep, would bounce up by a little every time.
constexpr float RestingSubsteps{2.f};

// Two particles of an object that is kept out of itself go through each other when they are no further than this at rest, in
// the distance they are kept at: the ones at that distance and the ones a rounding beyond it, as the particles of a cloth along
// its threads.
constexpr float NextToEachOther{1.001f};

// How far a particle of an object that is kept out of itself goes in a substep at the most, of the distance it is kept at:
// its velocity is cut to that, when the substep begins. Nothing looks for what a particle meets on its way in a substep: one
// that went further than the object is thick would be on the other side of it before anything pushed it back, and what is
// across stays across. From M. Mueller, Ten Minute Physics 15, "Self-collisions"
// (matthias-research.github.io/pages/tenMinutePhysics/15-selfCollision.html): maxVelocity = 0.2 * thickness / dt.
// What the constraints and the contacts move a particle by in a substep is not limited, only what it does with it afterwards.
constexpr float SelfTravelShare{0.2f};

}
