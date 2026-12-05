// The solids that the particles stay out of: where their surface is, and how they go where they are moved to.

#include "Support/GlmTesting.h"

#include "Physics/Colliders/MovingSolids.h"
#include "Physics/Colliders/Solid.h"

#include <glm/gtc/quaternion.hpp>
#include <gtest/gtest.h>

#include <cmath>
#include <vector>

namespace {

constexpr float Step{1.f / 60.f};

constexpr Solid UnitSphere{.Kind = SolidKind::Sphere, .Position = {1.f, 2.f, 3.f}, .HalfSize = glm::vec3{0.5f}};

// 2 m wide, 1 high, 4 deep.
constexpr Solid Slab{.Kind = SolidKind::Box, .Position = {1.f, 2.f, 3.f}, .HalfSize = {1.f, 0.5f, 2.f}};

}

TEST(Solid, TheSurfaceOfASphereIsItsRadiusFromItsCenter) {
    const auto outside{FindSurface(UnitSphere, {1.f, 2.f, 5.f})};
    EXPECT_VEC3_NEAR(outside.Normal, glm::vec3(0.f, 0.f, 1.f), 1e-6f);
    EXPECT_NEAR(outside.Distance, 1.5f, 1e-6f);

    const auto inside{FindSurface(UnitSphere, {0.9f, 2.f, 3.f})};
    EXPECT_VEC3_NEAR(inside.Normal, glm::vec3(-1.f, 0.f, 0.f), 1e-6f);
    EXPECT_NEAR(inside.Distance, -0.4f, 1e-6f);

    // From its center every way out is as short: up.
    const auto center{FindSurface(UnitSphere, UnitSphere.Position)};
    EXPECT_EQ(center.Normal, glm::vec3(0.f, 1.f, 0.f));
    EXPECT_EQ(center.Distance, -0.5f);
    EXPECT_EQ(FindReach(UnitSphere), 0.5f);
}

TEST(Solid, OutsideABoxTheSurfaceIsItsNearestPoint) {
    // Over a face.
    const auto overAFace{FindSurface(Slab, {1.5f, 3.f, 4.f})};
    EXPECT_VEC3_NEAR(overAFace.Normal, glm::vec3(0.f, 1.f, 0.f), 1e-6f);
    EXPECT_NEAR(overAFace.Distance, 0.5f, 1e-6f);

    // Beyond an edge: 3 along X and 4 along Y from it.
    const auto beyondAnEdge{FindSurface(Slab, {1.f - 1.f - 3.f, 2.f + 0.5f + 4.f, 3.f})};
    EXPECT_VEC3_NEAR(beyondAnEdge.Normal, glm::vec3(-0.6f, 0.8f, 0.f), 1e-6f);
    EXPECT_NEAR(beyondAnEdge.Distance, 5.f, 1e-6f);

    // Beyond a corner: 1, 2 and 2 from it.
    const auto beyondACorner{FindSurface(Slab, {1.f + 1.f + 1.f, 2.f - 0.5f - 2.f, 3.f - 2.f - 2.f})};
    EXPECT_VEC3_NEAR(beyondACorner.Normal, glm::vec3(1.f, -2.f, -2.f) / 3.f, 1e-6f);
    EXPECT_NEAR(beyondACorner.Distance, 3.f, 1e-6f);
    EXPECT_NEAR(FindReach(Slab), std::sqrt(1.f + 0.25f + 4.f), 1e-6f);
}

TEST(Solid, InsideABoxTheWayOutIsThroughTheNearestFace) {
    // 0.1 under the top, 0.3 from a side, 1.5 from an end.
    const auto nearTheTop{FindSurface(Slab, {1.7f, 2.4f, 3.5f})};
    EXPECT_VEC3_NEAR(nearTheTop.Normal, glm::vec3(0.f, 1.f, 0.f), 1e-6f);
    EXPECT_NEAR(nearTheTop.Distance, -0.1f, 1e-6f);

    const auto nearASide{FindSurface(Slab, {0.1f, 2.f, 3.5f})};
    EXPECT_VEC3_NEAR(nearASide.Normal, glm::vec3(-1.f, 0.f, 0.f), 1e-6f);
    EXPECT_NEAR(nearASide.Distance, -0.1f, 1e-6f);

    const auto nearAnEnd{FindSurface(Slab, {1.f, 2.f, 1.2f})};
    EXPECT_VEC3_NEAR(nearAnEnd.Normal, glm::vec3(0.f, 0.f, -1.f), 1e-6f);
    EXPECT_NEAR(nearAnEnd.Distance, -0.2f, 1e-6f);
}

TEST(Solid, ABoxThatIsTurnedHasItsFacesTurnedWithIt) {
    // A quarter turn around Z: what was its top looks towards -X, and its long side X is now along Y.
    auto turned{Slab};
    turned.Rotation = glm::angleAxis(glm::radians(90.f), glm::vec3{0.f, 0.f, 1.f});
    const auto beside{FindSurface(turned, {1.f - 2.f, 2.f, 3.f})};
    EXPECT_VEC3_NEAR(beside.Normal, glm::vec3(-1.f, 0.f, 0.f), 1e-6f);
    EXPECT_NEAR(beside.Distance, 1.5f, 1e-6f);
    const auto above{FindSurface(turned, {1.f, 2.f + 3.f, 3.f})};
    EXPECT_VEC3_NEAR(above.Normal, glm::vec3(0.f, 1.f, 0.f), 1e-6f);
    EXPECT_NEAR(above.Distance, 2.f, 1e-6f);
    const auto inside{FindSurface(turned, {1.f - 0.4f, 2.f, 3.f})};
    EXPECT_VEC3_NEAR(inside.Normal, glm::vec3(-1.f, 0.f, 0.f), 1e-6f);
    EXPECT_NEAR(inside.Distance, -0.1f, 1e-6f);
}

TEST(Solid, TheSurfaceOfACapsuleIsItsRadiusFromItsAxis) {
    // Half a meter thick around an axis of 2 m along Y, from (1, 1, 3) to (1, 3, 3).
    constexpr Solid pill{.Kind = SolidKind::Capsule, .Position = {1.f, 2.f, 3.f}, .HalfSize = {0.5f, 1.f, 0.f}};

    // Beside it: away from its axis.
    const auto beside{FindSurface(pill, {3.f, 2.4f, 3.f})};
    EXPECT_VEC3_NEAR(beside.Normal, glm::vec3(1.f, 0.f, 0.f), 1e-6f);
    EXPECT_NEAR(beside.Distance, 1.5f, 1e-6f);

    // Beyond an end, over it and to its side: away from the end of its axis, which is the center of a half sphere.
    const auto over{FindSurface(pill, {1.f, 4.5f, 3.f})};
    EXPECT_VEC3_NEAR(over.Normal, glm::vec3(0.f, 1.f, 0.f), 1e-6f);
    EXPECT_NEAR(over.Distance, 1.f, 1e-6f);
    const auto underToTheSide{FindSurface(pill, {1.f, 0.f, 4.f})};
    EXPECT_VEC3_NEAR(underToTheSide.Normal, glm::normalize(glm::vec3(0.f, -1.f, 1.f)), 1e-6f);
    EXPECT_NEAR(underToTheSide.Distance, std::sqrt(2.f) - 0.5f, 1e-6f);

    // Inside: out across its axis, and from its axis along its X.
    const auto inside{FindSurface(pill, {1.f, 2.5f, 2.8f})};
    EXPECT_VEC3_NEAR(inside.Normal, glm::vec3(0.f, 0.f, -1.f), 1e-6f);
    EXPECT_NEAR(inside.Distance, -0.3f, 1e-6f);
    const auto onItsAxis{FindSurface(pill, {1.f, 1.5f, 3.f})};
    EXPECT_EQ(onItsAxis.Normal, glm::vec3(1.f, 0.f, 0.f));
    EXPECT_EQ(onItsAxis.Distance, -0.5f);

    EXPECT_EQ(FindReach(pill), 1.5f);
}

TEST(Solid, ACapsuleThatIsTurnedHasItsAxisTurnedWithIt) {
    // A quarter of a turn around Z: its axis is along X, from (0, 2, 3) to (2, 2, 3).
    const Solid lying{.Kind = SolidKind::Capsule,
                      .Position = {1.f, 2.f, 3.f},
                      .Rotation = glm::angleAxis(glm::radians(90.f), glm::vec3{0.f, 0.f, 1.f}),
                      .HalfSize = {0.5f, 1.f, 0.f}};
    const auto over{FindSurface(lying, {1.7f, 4.f, 3.f})};
    EXPECT_VEC3_NEAR(over.Normal, glm::vec3(0.f, 1.f, 0.f), 1e-6f);
    EXPECT_NEAR(over.Distance, 1.5f, 1e-6f);
    const auto beyondItsEnd{FindSurface(lying, {3.5f, 2.f, 3.f})};
    EXPECT_VEC3_NEAR(beyondItsEnd.Normal, glm::vec3(1.f, 0.f, 0.f), 1e-6f);
    EXPECT_NEAR(beyondItsEnd.Distance, 1.f, 1e-6f);
    // On its axis: out along what its X became.
    const auto onItsAxis{FindSurface(lying, {1.5f, 2.f, 3.f})};
    EXPECT_VEC3_NEAR(onItsAxis.Normal, glm::vec3(0.f, 1.f, 0.f), 1e-6f);
}

TEST(MovingSolids, ASolidThatIsSetIsThereAtOnce) {
    MovingSolids solids{};
    solids.Set(std::vector{UnitSphere, Slab});
    ASSERT_EQ(solids.Get().size(), 2u);
    EXPECT_EQ(solids.Get()[1].Position, Slab.Position);
    EXPECT_EQ(solids.Get()[1].Kind, SolidKind::Box);
    solids.BeginStep(Step);
    EXPECT_FALSE(solids.Advance(0.5f)) << "nothing moves";
    EXPECT_EQ(solids.GetMotions()[0].Velocity, glm::vec3{0.f});
    EXPECT_EQ(solids.GetMotions()[1].AngularVelocity, glm::vec3{0.f});
    solids.EndStep();
    EXPECT_EQ(solids.Get()[0].Position, UnitSphere.Position);
}

TEST(MovingSolids, ASolidThatIsMovedGoesThereDuringTheStep) {
    MovingSolids solids{};
    solids.Set(std::vector{Slab});
    auto target{Slab};
    target.Position += glm::vec3{0.6f, 0.f, -0.3f};
    target.Rotation = glm::angleAxis(glm::radians(60.f), glm::vec3{0.f, 1.f, 0.f});
    solids.Move(0, target);
    EXPECT_EQ(solids.Get()[0].Position, Slab.Position) << "not yet";
    EXPECT_EQ(solids.GetTargets()[0].Position, target.Position);

    solids.BeginStep(Step);
    // How fast it goes: there in a step, a third of a turn of 180 degrees.
    EXPECT_VEC3_NEAR(solids.GetMotions()[0].Velocity, glm::vec3(0.6f, 0.f, -0.3f) / Step, 1e-4f);
    EXPECT_VEC3_NEAR(solids.GetMotions()[0].AngularVelocity, glm::vec3(0.f, glm::radians(60.f), 0.f) / Step, 1e-3f);
    EXPECT_TRUE(solids.Advance(0.5f));
    EXPECT_VEC3_NEAR(solids.Get()[0].Position, Slab.Position + glm::vec3(0.3f, 0.f, -0.15f), 1e-6f);
    // Half the turn: its X axis is 30 degrees towards -Z.
    EXPECT_VEC3_NEAR(solids.Get()[0].Rotation * glm::vec3(1.f, 0.f, 0.f), glm::vec3(std::cos(glm::radians(30.f)), 0.f, -std::sin(glm::radians(30.f))), 1e-6f);
    EXPECT_TRUE(solids.Advance(1.f));
    solids.EndStep();
    EXPECT_EQ(solids.Get()[0].Position, target.Position);
    EXPECT_EQ(solids.Get()[0].Rotation, target.Rotation);

    // And stays: the step after it does not move.
    solids.BeginStep(Step);
    EXPECT_EQ(solids.GetMotions()[0].Velocity, glm::vec3{0.f});
    EXPECT_EQ(solids.GetMotions()[0].AngularVelocity, glm::vec3{0.f});
    EXPECT_FALSE(solids.Advance(0.5f));
}

TEST(MovingSolids, ASolidTurnsTheShorterWayRound) {
    MovingSolids solids{};
    solids.Set(std::vector{Slab});
    // The same rotation of 20 degrees written with the other of its two quaternions: not 340 the other way.
    auto target{Slab};
    target.Rotation = -glm::angleAxis(glm::radians(20.f), glm::vec3{1.f, 0.f, 0.f});
    solids.Move(0, target);
    solids.BeginStep(Step);
    EXPECT_VEC3_NEAR(solids.GetMotions()[0].AngularVelocity, glm::vec3(glm::radians(20.f), 0.f, 0.f) / Step, 1e-3f);
    static_cast<void>(solids.Advance(0.5f));
    EXPECT_VEC3_NEAR(solids.Get()[0].Rotation * glm::vec3(0.f, 1.f, 0.f), glm::vec3(0.f, std::cos(glm::radians(10.f)), std::sin(glm::radians(10.f))), 1e-6f);
}

TEST(MovingSolids, ASolidTakesTheSizeAndTheKindItIsMovedWithAtOnce) {
    MovingSolids solids{};
    solids.Set(std::vector{Slab});
    solids.Move(0, {.Kind = SolidKind::Sphere, .Position = {9.f, 0.f, 0.f}, .HalfSize = glm::vec3{3.f}});
    EXPECT_EQ(solids.Get()[0].Kind, SolidKind::Sphere);
    EXPECT_EQ(solids.Get()[0].HalfSize, glm::vec3{3.f});
    EXPECT_EQ(solids.Get()[0].Position, Slab.Position) << "where it is, until the step";
}

TEST(MovingSolids, TranslatingMovesWhereTheyAreAndWhereTheyGo) {
    MovingSolids solids{};
    solids.Set(std::vector{UnitSphere});
    auto target{UnitSphere};
    target.Position = {5.f, 5.f, 5.f};
    solids.Move(0, target);
    solids.Translate({-1.f, 10.f, 0.f});
    EXPECT_EQ(solids.Get()[0].Position, glm::vec3(0.f, 12.f, 3.f));
    EXPECT_EQ(solids.GetTargets()[0].Position, glm::vec3(4.f, 15.f, 5.f));
    solids.BeginStep(Step);
    EXPECT_VEC3_NEAR(solids.GetMotions()[0].Velocity, glm::vec3(4.f, 3.f, 2.f) / Step, 1e-3f) << "as fast as before";
}
