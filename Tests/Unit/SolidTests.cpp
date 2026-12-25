// The solids that the particles stay out of: where their surface is, and how they go where they are moved to.

#include "Support/GlmTesting.h"

#include "AssetStores/MeshShapes.h"
#include "Physics/Colliders/MovingSolids.h"
#include "Physics/Colliders/Solid.h"
#include "Physics/Colliders/TriangleBvh.h"

#include <glm/gtc/quaternion.hpp>
#include <gtest/gtest.h>

#include <array>
#include <cmath>
#include <limits>
#include <tuple>
#include <variant>
#include <vector>

namespace {

constexpr float Step{1.f / 60.f};

constexpr Solid UnitSphere{.Shape = SolidSphere{.Radius = 0.5f}, .Position = {1.f, 2.f, 3.f}};

// 2 m wide, 1 high, 4 deep.
constexpr Solid Slab{.Shape = SolidBox{.HalfExtents = {1.f, 0.5f, 2.f}}, .Position = {1.f, 2.f, 3.f}};

}

TEST(Solid, TheSurfaceOfASphereIsItsRadiusFromItsCenter) {
    const auto outside{FindSurfaceDistance(UnitSphere, {1.f, 2.f, 5.f})};
    EXPECT_VEC3_NEAR(outside.Normal, glm::vec3(0.f, 0.f, 1.f), 1e-6f);
    EXPECT_NEAR(outside.Distance, 1.5f, 1e-6f);

    const auto inside{FindSurfaceDistance(UnitSphere, {0.9f, 2.f, 3.f})};
    EXPECT_VEC3_NEAR(inside.Normal, glm::vec3(-1.f, 0.f, 0.f), 1e-6f);
    EXPECT_NEAR(inside.Distance, -0.4f, 1e-6f);

    // At its center every direction is as good: up.
    const auto center{FindSurfaceDistance(UnitSphere, UnitSphere.Position)};
    EXPECT_EQ(center.Normal, glm::vec3(0.f, 1.f, 0.f));
    EXPECT_EQ(center.Distance, -0.5f);
    EXPECT_EQ(FindBoundingRadius(UnitSphere), 0.5f);
}

TEST(Solid, OutsideABoxTheSurfaceIsItsNearestPoint) {
    // Over a face.
    const auto overAFace{FindSurfaceDistance(Slab, {1.5f, 3.f, 4.f})};
    EXPECT_VEC3_NEAR(overAFace.Normal, glm::vec3(0.f, 1.f, 0.f), 1e-6f);
    EXPECT_NEAR(overAFace.Distance, 0.5f, 1e-6f);

    // Beyond an edge: 3 along X and 4 along Y from it.
    const auto beyondAnEdge{FindSurfaceDistance(Slab, {1.f - 1.f - 3.f, 2.f + 0.5f + 4.f, 3.f})};
    EXPECT_VEC3_NEAR(beyondAnEdge.Normal, glm::vec3(-0.6f, 0.8f, 0.f), 1e-6f);
    EXPECT_NEAR(beyondAnEdge.Distance, 5.f, 1e-6f);

    // Beyond a corner: 1, 2 and 2 from it.
    const auto beyondACorner{FindSurfaceDistance(Slab, {1.f + 1.f + 1.f, 2.f - 0.5f - 2.f, 3.f - 2.f - 2.f})};
    EXPECT_VEC3_NEAR(beyondACorner.Normal, glm::vec3(1.f, -2.f, -2.f) / 3.f, 1e-6f);
    EXPECT_NEAR(beyondACorner.Distance, 3.f, 1e-6f);
    EXPECT_NEAR(FindBoundingRadius(Slab), std::sqrt(1.f + 0.25f + 4.f), 1e-6f);
}

TEST(Solid, InsideABoxTheNormalIsTheOneOfTheNearestFace) {
    // 0.1 under the top, 0.3 from a side, 1.5 from an end.
    const auto nearTheTop{FindSurfaceDistance(Slab, {1.7f, 2.4f, 3.5f})};
    EXPECT_VEC3_NEAR(nearTheTop.Normal, glm::vec3(0.f, 1.f, 0.f), 1e-6f);
    EXPECT_NEAR(nearTheTop.Distance, -0.1f, 1e-6f);

    const auto nearASide{FindSurfaceDistance(Slab, {0.1f, 2.f, 3.5f})};
    EXPECT_VEC3_NEAR(nearASide.Normal, glm::vec3(-1.f, 0.f, 0.f), 1e-6f);
    EXPECT_NEAR(nearASide.Distance, -0.1f, 1e-6f);

    const auto nearAnEnd{FindSurfaceDistance(Slab, {1.f, 2.f, 1.2f})};
    EXPECT_VEC3_NEAR(nearAnEnd.Normal, glm::vec3(0.f, 0.f, -1.f), 1e-6f);
    EXPECT_NEAR(nearAnEnd.Distance, -0.2f, 1e-6f);
}

TEST(Solid, ABoxThatIsTurnedHasItsFacesTurnedWithIt) {
    // A quarter turn around Z: what was its top looks towards -X, and its long side X is now along Y.
    auto turned{Slab};
    turned.Rotation = glm::angleAxis(glm::radians(90.f), glm::vec3{0.f, 0.f, 1.f});
    const auto beside{FindSurfaceDistance(turned, {1.f - 2.f, 2.f, 3.f})};
    EXPECT_VEC3_NEAR(beside.Normal, glm::vec3(-1.f, 0.f, 0.f), 1e-6f);
    EXPECT_NEAR(beside.Distance, 1.5f, 1e-6f);
    const auto above{FindSurfaceDistance(turned, {1.f, 2.f + 3.f, 3.f})};
    EXPECT_VEC3_NEAR(above.Normal, glm::vec3(0.f, 1.f, 0.f), 1e-6f);
    EXPECT_NEAR(above.Distance, 2.f, 1e-6f);
    const auto inside{FindSurfaceDistance(turned, {1.f - 0.4f, 2.f, 3.f})};
    EXPECT_VEC3_NEAR(inside.Normal, glm::vec3(-1.f, 0.f, 0.f), 1e-6f);
    EXPECT_NEAR(inside.Distance, -0.1f, 1e-6f);
}

TEST(Solid, TheSurfaceOfACapsuleIsItsRadiusFromItsAxis) {
    // Half a meter thick around an axis of 2 m along Y, from (1, 1, 3) to (1, 3, 3).
    constexpr Solid pill{.Shape = SolidCapsule{.Radius = 0.5f, .HalfLength = 1.f}, .Position = {1.f, 2.f, 3.f}};

    // Beside it: away from its axis.
    const auto beside{FindSurfaceDistance(pill, {3.f, 2.4f, 3.f})};
    EXPECT_VEC3_NEAR(beside.Normal, glm::vec3(1.f, 0.f, 0.f), 1e-6f);
    EXPECT_NEAR(beside.Distance, 1.5f, 1e-6f);

    // Beyond an end, over it and to its side: away from the end of its axis, which is the center of a half sphere.
    const auto over{FindSurfaceDistance(pill, {1.f, 4.5f, 3.f})};
    EXPECT_VEC3_NEAR(over.Normal, glm::vec3(0.f, 1.f, 0.f), 1e-6f);
    EXPECT_NEAR(over.Distance, 1.f, 1e-6f);
    const auto underToTheSide{FindSurfaceDistance(pill, {1.f, 0.f, 4.f})};
    EXPECT_VEC3_NEAR(underToTheSide.Normal, glm::normalize(glm::vec3(0.f, -1.f, 1.f)), 1e-6f);
    EXPECT_NEAR(underToTheSide.Distance, std::sqrt(2.f) - 0.5f, 1e-6f);

    // Inside: out across its axis, and from its axis along its X.
    const auto inside{FindSurfaceDistance(pill, {1.f, 2.5f, 2.8f})};
    EXPECT_VEC3_NEAR(inside.Normal, glm::vec3(0.f, 0.f, -1.f), 1e-6f);
    EXPECT_NEAR(inside.Distance, -0.3f, 1e-6f);
    const auto onItsAxis{FindSurfaceDistance(pill, {1.f, 1.5f, 3.f})};
    EXPECT_EQ(onItsAxis.Normal, glm::vec3(1.f, 0.f, 0.f));
    EXPECT_EQ(onItsAxis.Distance, -0.5f);

    EXPECT_EQ(FindBoundingRadius(pill), 1.5f);
}

TEST(Solid, ACapsuleThatIsTurnedHasItsAxisTurnedWithIt) {
    // A quarter of a turn around Z: its axis is along X, from (0, 2, 3) to (2, 2, 3).
    const Solid lying{.Shape = SolidCapsule{.Radius = 0.5f, .HalfLength = 1.f},
                      .Position = {1.f, 2.f, 3.f},
                      .Rotation = glm::angleAxis(glm::radians(90.f), glm::vec3{0.f, 0.f, 1.f})};
    const auto over{FindSurfaceDistance(lying, {1.7f, 4.f, 3.f})};
    EXPECT_VEC3_NEAR(over.Normal, glm::vec3(0.f, 1.f, 0.f), 1e-6f);
    EXPECT_NEAR(over.Distance, 1.5f, 1e-6f);
    const auto beyondItsEnd{FindSurfaceDistance(lying, {3.5f, 2.f, 3.f})};
    EXPECT_VEC3_NEAR(beyondItsEnd.Normal, glm::vec3(1.f, 0.f, 0.f), 1e-6f);
    EXPECT_NEAR(beyondItsEnd.Distance, 1.f, 1e-6f);
    // On its axis: out along what its X became.
    const auto onItsAxis{FindSurfaceDistance(lying, {1.5f, 2.f, 3.f})};
    EXPECT_VEC3_NEAR(onItsAxis.Normal, glm::vec3(0.f, 1.f, 0.f), 1e-6f);
}

namespace {

// A square of 2 m on the XZ plane, through the origin.
TriangleBvh MakeFloor() {
    constexpr std::array<glm::vec3, 4> corners{glm::vec3{-1.f, 0.f, -1.f}, glm::vec3{1.f, 0.f, -1.f}, glm::vec3{1.f, 0.f, 1.f}, glm::vec3{-1.f, 0.f, 1.f}};
    constexpr std::array<uint32_t, 6> indices{0, 1, 2, 0, 2, 3};
    return TriangleBvh{corners, indices};
}

}

TEST(Solid, AMeshHasNoInsideSoAPointIsAlwaysOutOfIt) {
    const auto floor{MakeFloor()};
    const Solid mesh{.Shape = SolidMesh{.Triangles = &floor}};
    const auto below{FindSurfaceDistance(mesh, {0.2f, -0.05f, 0.3f})};
    EXPECT_VEC3_NEAR(below.Normal, glm::vec3(0.f, -1.f, 0.f), 1e-6f);
    EXPECT_NEAR(below.Distance, 0.05f, 1e-6f);
}

TEST(Solid, AParticleThatWentThroughAMeshIsOnTheSideItCameFrom) {
    const auto floor{MakeFloor()};
    const Solid mesh{.Shape = SolidMesh{.Scale = glm::vec3{2.f}, .Triangles = &floor}, .Position = {0.f, 1.f, 0.f}};
    const auto through{FindContact(mesh, {0.2f, 1.1f, 0.3f}, {0.2f, 0.95f, 0.3f}, 0.02f)};
    EXPECT_VEC3_NEAR(through.Normal, glm::vec3(0.f, 1.f, 0.f), 1e-6f);
    EXPECT_NEAR(through.Distance, -0.05f, 1e-6f);
}

TEST(Solid, AMeshCanHaveANonUniformScale) {
    const auto floor{MakeFloor()};
    // 6 m along X, 1 m along Z, turned by a quarter around Y: 6 m along Z.
    const Solid mesh{.Shape = SolidMesh{.Scale = {3.f, 1.f, 0.5f}, .Triangles = &floor},
                     .Position = {0.f, 1.f, 0.f},
                     .Rotation = glm::angleAxis(glm::radians(90.f), glm::vec3{0.f, 1.f, 0.f})};
    EXPECT_NEAR(FindSurfaceDistance(mesh, {0.f, 1.5f, 2.9f}).Distance, 0.5f, 1e-5f);
    const auto beside{FindSurfaceDistance(mesh, {2.5f, 1.f, 0.f})};
    EXPECT_NEAR(beside.Distance, 2.f, 1e-5f);
    EXPECT_VEC3_NEAR(beside.Normal, glm::vec3(1.f, 0.f, 0.f), 1e-5f);
    EXPECT_NEAR(FindBoundingRadius(mesh), glm::length(glm::vec2{3.f, 0.5f}), 1e-5f);
}

TEST(Solid, AMeshWithoutSizeAlongAnAxisIsStillASurface) {
    // A cube that its scale makes flat: its sides have no area left, only the two faces that are now the same one.
    const auto cube{MeshShapes::MakeBox(glm::vec3{0.5f})};
    const TriangleBvh triangles{cube.Vertices, cube.Indices};
    const Solid mesh{.Shape = SolidMesh{.Scale = {4.f, 0.f, 4.f}, .Triangles = &triangles}, .Position = {0.f, 1.f, 0.f}};
    // Over the middle, over the border, and beside it.
    for (const auto& [point, distance, normal] : {std::tuple{glm::vec3{0.3f, 1.25f, 0.4f}, 0.25f, glm::vec3{0.f, 1.f, 0.f}},
                                                  std::tuple{glm::vec3{2.f, 0.75f, 0.4f}, 0.25f, glm::vec3{0.f, -1.f, 0.f}},
                                                  std::tuple{glm::vec3{3.f, 1.f, 0.4f}, 1.f, glm::vec3{1.f, 0.f, 0.f}}}) {
        const auto found{FindSurfaceDistance(mesh, point)};
        EXPECT_NEAR(found.Distance, distance, 1e-5f);
        EXPECT_VEC3_NEAR(found.Normal, normal, 1e-5f);
    }
    // Exactly on a corner, which belongs to the sides too: only the faces have a normal.
    EXPECT_NEAR(std::abs(FindSurfaceDistance(mesh, {2.f, 1.f, 2.f}).Normal.y), 1.f, 1e-5f);
}

TEST(Solid, AMeshIsLookedForOnlyAsFarAsTheParticleWentAndItsRadius) {
    const auto floor{MakeFloor()};
    const Solid mesh{.Shape = SolidMesh{.Triangles = &floor}};
    EXPECT_EQ(FindContact(mesh, {0.f, 5.f, 0.f}, {0.f, 4.9f, 0.f}, 0.1f).Distance, std::numeric_limits<float>::max());
    EXPECT_NEAR(FindContact(mesh, {0.f, 0.15f, 0.f}, {0.f, 0.05f, 0.f}, 0.1f).Distance, 0.05f, 1e-6f);
}

TEST(Solid, ASphereABoxAndACapsuleHaveTheirContactWhereTheParticleIs) {
    const auto contact{FindContact(Slab, {1.5f, 9.f, 4.f}, {1.5f, 3.f, 4.f}, 0.1f)};
    const auto distance{FindSurfaceDistance(Slab, {1.5f, 3.f, 4.f})};
    EXPECT_EQ(contact.Normal, distance.Normal);
    EXPECT_EQ(contact.Distance, distance.Distance);
}

TEST(MovingSolids, ASolidThatIsSetIsThereAtOnce) {
    MovingSolids solids{};
    solids.Set(std::vector{UnitSphere, Slab});
    ASSERT_EQ(solids.Get().size(), 2u);
    EXPECT_EQ(solids.Get()[1].Position, Slab.Position);
    EXPECT_TRUE(std::holds_alternative<SolidBox>(solids.Get()[1].Shape));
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
    solids.Move(0, {.Shape = SolidSphere{.Radius = 3.f}, .Position = {9.f, 0.f, 0.f}});
    ASSERT_TRUE(std::holds_alternative<SolidSphere>(solids.Get()[0].Shape));
    EXPECT_EQ(std::get<SolidSphere>(solids.Get()[0].Shape).Radius, 3.f);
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
