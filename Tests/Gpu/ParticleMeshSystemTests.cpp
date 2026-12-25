// The meshes of the cloths and of the ropes: made once, and moved at every frame where the physics says the particles are, in
// DrawnParticles, or in PhysicsEffectsState for the ones that are effects. The shapes are tested in ParticleSurfacesTests.

#include "AssetStores/MeshStore.h"
#include "Coordinates/Transform.h"
#include "DataStructures/Box.h"
#include "Support/GlmTesting.h"
#include "Support/GpuTest.h"

#include "AssetStores/AssetLibrary.h"
#include "AssetStores/MeshShapes.h"
#include "Components/BoundingBox.h"
#include "Components/Material.h"
#include "Components/Mesh.h"
#include "Components/MeshNode.h"
#include "Components/ParticleMesh.h"
#include "Components/Physics/Cloth.h"
#include "Components/Physics/EffectBody.h"
#include "Components/Physics/ParticleBody.h"
#include "Components/Physics/PhysicsEffectTag.h"
#include "Components/Physics/Rope.h"
#include "Components/Transforms/RelativeTransform.h"
#include "Components/Transforms/WorldTransform.h"
#include "Core/EntityUtils.h"
#include "Core/Factories/MeshNodeFactory.h"
#include "Core/Factories/PhysicsFactory.h"
#include "Core/TransformUtils.h"
#include "Physics/Gpu/GpuParticleSolver.h"
#include "Physics/Particles/ParticleRange.h"
#include "Platform/Gpu/GpuBuffer.h"
#include "Platform/Gpu/GpuDevice.h"
#include "Platform/Paths.h"
#include "RenderingComponents/ParticleSurfaces.h"
#include "Resources/DrawnParticles.h"
#include "Resources/FrameTime.h"
#include "Resources/PhysicsEffectsState.h"
#include "Resources/PhysicsSettings.h"
#include "Systems/ParticleMeshSystem.h"
#include "Systems/PhysicsEffectsSystem.h"
#include "Systems/PhysicsSystem.h"
#include "Systems/TransformSystem.h"

#include <entt/entt.hpp>
#include <glm/gtc/quaternion.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <memory>
#include <vector>

namespace {

constexpr Cloth SmallCloth{.Size = {2.f, 1.f}, .Segments = {4, 2}};

constexpr uint32_t SmallClothColumns{5};

constexpr uint32_t SmallClothRows{3};

class ParticleMeshSystemTest : public GpuTest {
protected:
    void SetUp() override {
        GpuTest::SetUp();
        if (IsSkipped()) {
            return;
        }
        Assets = std::make_unique<AssetLibrary>(Registry, Device());
        System = std::make_unique<ParticleMeshSystem>(Device(), Assets->Meshes, Assets->Materials, Paths::GetSpirvDirectory());
        Transforms.Init(Registry);
    }

    entt::entity MakeCloth(const Transform& transform = Transform{}, const Cloth& cloth = SmallCloth) {
        const auto entity{Registry.create()};
        TransformUtils::AddTransform(Registry, entity, transform);
        PhysicsFactory::AddCloth(Registry, entity, cloth);
        return entity;
    }

    entt::entity MakeRope(const Transform& transform, const Rope& rope) {
        const auto entity{Registry.create()};
        TransformUtils::AddTransform(Registry, entity, transform);
        PhysicsFactory::AddRope(Registry, entity, rope);
        return entity;
    }

    // What the physics would write for an object whose particles are at positions, after the ones already there.
    void AddObject(const entt::entity entity, const std::vector<glm::vec3>& positions) {
        Drawn.Objects.push_back({.Entity = entity, .First = static_cast<uint32_t>(Drawn.Positions.size()), .Count = static_cast<uint32_t>(positions.size())});
        Drawn.Positions.append_range(positions);
    }

    // A grid of particles, row after row: particle (column, row) is at origin + column * alongColumns + row * alongRows.
    static std::vector<glm::vec3> MakeParticles(const glm::vec3 origin, const glm::vec3 alongColumns, const glm::vec3 alongRows,
                                                const uint32_t columns = SmallClothColumns, const uint32_t rows = SmallClothRows) {
        std::vector<glm::vec3> positions{};
        for (uint32_t row{0}; row < rows; ++row) {
            for (uint32_t column{0}; column < columns; ++column) {
                positions.push_back(origin + static_cast<float>(column) * alongColumns + static_cast<float>(row) * alongRows);
            }
        }
        return positions;
    }

    // The only mesh entity of an object.
    entt::entity MeshEntityOf(const entt::entity object) { return Registry.get<MeshNode>(object).Meshes.front(); }

    RawMeshData GeometryOf(const entt::entity object) { return Assets->Meshes.Read(Registry.get<ParticleMesh>(object).Shape); }

    // What the physics would write for an object that is an effect, whose particles come after the ones already there: where they are
    // and where they were before the last step, relative to Effects.Origin.
    void AddEffect(const entt::entity entity, const std::vector<glm::vec3>& positions, const std::vector<glm::vec3>& previousPositions) {
        if (ParticleBuffers.empty()) {
            // Their addresses are kept in Effects: no more than these two.
            ParticleBuffers.reserve(2);
            ParticleBuffers.emplace_back(Device(), GpuBufferUsage::Storage);
            ParticleBuffers.emplace_back(Device(), GpuBufferUsage::Storage);
        }
        const ParticleRange particles{.First = static_cast<uint32_t>(GpuParticles[0].size()), .Count = static_cast<uint32_t>(positions.size())};
        Registry.emplace<EffectBody>(entity, EffectBody{.Particles = particles});
        for (const auto position : positions) {
            GpuParticles[0].emplace_back(position, 1.f);
        }
        for (const auto position : previousPositions) {
            GpuParticles[1].emplace_back(position, 1.f);
        }
        for (const auto buffer : {0uz, 1uz}) {
            ParticleBuffers[buffer].SetData(GpuParticles[buffer]);
        }
        Effects.PositionBuffer = &ParticleBuffers[0];
        Effects.PreviousPositionBuffer = &ParticleBuffers[1];
    }

    void ClearEffects() {
        Registry.clear<EffectBody>();
        GpuParticles = {};
    }

    const Box& BoundsOf(const entt::entity object) { return Assets->Meshes.Get(Registry.get<ParticleMesh>(object).Shape)->Bounds; }

    entt::registry Registry{};
    DrawnParticles& Drawn{Registry.ctx().emplace<DrawnParticles>()};
    PhysicsEffectsState& Effects{Registry.ctx().emplace<PhysicsEffectsState>()};
    std::unique_ptr<AssetLibrary> Assets{};
    std::unique_ptr<ParticleMeshSystem> System{};
    TransformSystem Transforms{};

    // The buffers of AddEffect(), and what they hold: where the particles are, and where they were.
    std::vector<GpuBuffer> ParticleBuffers{};
    std::array<std::vector<glm::vec4>, 2> GpuParticles{};
};

}

TEST_F(ParticleMeshSystemTest, AClothGetsAMeshNodeWithAVertexForEachParticle) {
    const auto cloth{MakeCloth()};
    AddObject(cloth, MakeParticles(glm::vec3{0.f}, {0.5f, 0.f, 0.f}, {0.f, 0.f, 0.5f}));
    System->Update(Registry);

    ASSERT_TRUE((Registry.all_of<MeshNode, ParticleMesh, BoundingBox>(cloth)));
    ASSERT_EQ(Registry.get<MeshNode>(cloth).Meshes.size(), 1u);
    const auto meshEntity{MeshEntityOf(cloth)};
    EXPECT_EQ(Registry.get<MeshOwner>(meshEntity).Node, cloth);
    EXPECT_EQ(Registry.get<Mesh>(meshEntity).Value, Registry.get<ParticleMesh>(cloth).Shape);

    const auto* const mesh{Assets->Meshes.Get(Registry.get<ParticleMesh>(cloth).Shape)};
    ASSERT_NE(mesh, nullptr);
    EXPECT_EQ(mesh->VertexCount, SmallClothColumns * SmallClothRows);
    EXPECT_EQ(mesh->IndexCount, SmallCloth.Segments.x * SmallCloth.Segments.y * 6u);
    // The triangles and the texture coordinates of the grid.
    const auto grid{MeshShapes::MakeGrid(SmallCloth.Size * 0.5f, SmallCloth.Segments)};
    EXPECT_EQ(GeometryOf(cloth).Indices, grid.Indices);
    EXPECT_EQ(GeometryOf(cloth).TextureCoords, grid.TextureCoords);
}

TEST_F(ParticleMeshSystemTest, AClothIsSeenFromBothSides) {
    const auto cloth{MakeCloth()};
    AddObject(cloth, MakeParticles(glm::vec3{0.f}, {0.5f, 0.f, 0.f}, {0.f, 0.f, 0.5f}));
    System->Update(Registry);
    const auto* const material{Assets->Materials.Get(Registry.get<Material>(MeshEntityOf(cloth)).Value)};
    ASSERT_NE(material, nullptr);
    EXPECT_TRUE(material->IsTwoSided);
}

TEST_F(ParticleMeshSystemTest, TheClothsShareTheirMaterialButNotTheirMesh) {
    const auto a{MakeCloth()};
    const auto b{MakeCloth()};
    AddObject(a, MakeParticles(glm::vec3{0.f}, {0.5f, 0.f, 0.f}, {0.f, 0.f, 0.5f}));
    AddObject(b, MakeParticles(glm::vec3{5.f}, {0.5f, 0.f, 0.f}, {0.f, 0.f, 0.5f}));
    System->Update(Registry);
    EXPECT_EQ(Registry.get<Material>(MeshEntityOf(a)).Value, Registry.get<Material>(MeshEntityOf(b)).Value);
    EXPECT_NE(Registry.get<ParticleMesh>(a).Shape, Registry.get<ParticleMesh>(b).Shape);
    EXPECT_EQ(Assets->Materials.GetCount(), 1u);
}

TEST_F(ParticleMeshSystemTest, TheVerticesAreDrawnWhereTheParticlesAre) {
    // Moved, turned and with a non-uniform scale; with another cloth before it in the resource.
    const Transform transform{{1.f, 2.f, 3.f}, glm::angleAxis(glm::radians(90.f), glm::vec3{0.f, 1.f, 0.f}), {2.f, 0.5f, 3.f}};
    const auto other{MakeCloth()};
    const auto cloth{MakeCloth(transform)};
    auto particles{MakeParticles({4.f, 5.f, 6.f}, {0.3f, 0.1f, 0.f}, {0.f, -0.2f, 0.4f})};
    particles[7] += glm::vec3{0.1f, 0.2f, 0.3f};
    AddObject(other, MakeParticles(glm::vec3{0.f}, {0.5f, 0.f, 0.f}, {0.f, 0.f, 0.5f}));
    AddObject(cloth, particles);
    System->Update(Registry);
    Transforms.Update(Registry);

    // In the same frame its mesh is where its node is, and that puts each vertex on its particle.
    const auto& world{Registry.get<WorldTransform>(MeshEntityOf(cloth)).Value};
    EXPECT_VEC3_NEAR(world.Position, transform.Position, 1e-6f);
    EXPECT_EQ(world.Scale, transform.Scale);
    const auto vertices{GeometryOf(cloth).Vertices};
    ASSERT_EQ(vertices.size(), particles.size());
    for (std::size_t i{0}; i < vertices.size(); ++i) {
        EXPECT_VEC3_NEAR(world.TransformPosition(vertices[i]), particles[i], 1e-5f) << i;
    }
}

TEST_F(ParticleMeshSystemTest, TheVerticesFollowTheParticlesAtEveryUpdate) {
    const auto cloth{MakeCloth()};
    AddObject(cloth, MakeParticles(glm::vec3{0.f}, {0.5f, 0.f, 0.f}, {0.f, 0.f, 0.5f}));
    System->Update(Registry);
    const auto shape{Registry.get<ParticleMesh>(cloth).Shape};
    const auto meshEntity{MeshEntityOf(cloth)};

    const auto moved{MakeParticles({0.f, -1.f, 0.f}, {0.4f, 0.f, 0.1f}, {0.f, -0.5f, 0.f})};
    Drawn = {};
    AddObject(cloth, moved);
    System->Update(Registry);
    EXPECT_EQ(GeometryOf(cloth).Vertices, moved);
    // The same mesh, moved: nothing is made again.
    EXPECT_EQ(Registry.get<ParticleMesh>(cloth).Shape, shape);
    EXPECT_EQ(MeshEntityOf(cloth), meshEntity);
    EXPECT_EQ(Assets->Meshes.GetCount(), 1u);
}

TEST_F(ParticleMeshSystemTest, TheNormalsAreTheOnesOfTheSurface) {
    // Flat as it is made: up.
    const auto flat{MakeCloth()};
    // Hanging from its edge: rows towards -Y. Turned around X by -90 degrees, up becomes +Z.
    const auto hanging{MakeCloth()};
    // Scaled and turned: the normals are in the space of the entity, and of length 1.
    const auto turned{MakeCloth(Transform{{0.f, 0.f, 0.f}, glm::angleAxis(glm::radians(90.f), glm::vec3{1.f, 0.f, 0.f}), 3.f})};
    AddObject(flat, MakeParticles(glm::vec3{0.f}, {0.5f, 0.f, 0.f}, {0.f, 0.f, 0.5f}));
    AddObject(hanging, MakeParticles(glm::vec3{0.f}, {0.5f, 0.f, 0.f}, {0.f, -0.5f, 0.f}));
    AddObject(turned, MakeParticles(glm::vec3{0.f}, {0.5f, 0.f, 0.f}, {0.f, -0.5f, 0.f}));
    System->Update(Registry);

    for (const auto normal : GeometryOf(flat).Normals) {
        EXPECT_VEC3_NEAR(normal, glm::vec3(0.f, 1.f, 0.f), 1e-6f);
    }
    for (const auto normal : GeometryOf(hanging).Normals) {
        EXPECT_VEC3_NEAR(normal, glm::vec3(0.f, 0.f, 1.f), 1e-6f);
    }
    // In the world the surface is the hanging one, whatever its entity does.
    const auto& rotation{Registry.get<RelativeTransform>(turned).Value.Rotation};
    for (const auto normal : GeometryOf(turned).Normals) {
        EXPECT_VEC3_NEAR(rotation * normal, glm::vec3(0.f, 0.f, 1.f), 1e-5f);
    }
}

TEST_F(ParticleMeshSystemTest, TheNormalsOfABentClothTurnWithIt) {
    // Flat for the first two rows, then straight down: a fold along X.
    const auto cloth{MakeCloth()};
    auto particles{MakeParticles(glm::vec3{0.f}, {0.5f, 0.f, 0.f}, {0.f, 0.f, 0.5f})};
    for (uint32_t column{0}; column < SmallClothColumns; ++column) {
        particles[2 * SmallClothColumns + column] = particles[SmallClothColumns + column] + glm::vec3{0.f, -0.5f, 0.f};
    }
    AddObject(cloth, particles);
    System->Update(Registry);

    const auto normals{GeometryOf(cloth).Normals};
    const auto diagonal{glm::normalize(glm::vec3{0.f, 1.f, 1.f})};
    for (uint32_t column{0}; column < SmallClothColumns; ++column) {
        EXPECT_VEC3_NEAR(normals[column], glm::vec3(0.f, 1.f, 0.f), 1e-6f) << "on the flat part";
        EXPECT_VEC3_NEAR(normals[SmallClothColumns + column], diagonal, 1e-6f) << "on the fold: between its two sides";
        EXPECT_VEC3_NEAR(normals[2 * SmallClothColumns + column], glm::vec3(0.f, 0.f, 1.f), 1e-6f) << "on the part that hangs";
    }
}

TEST_F(ParticleMeshSystemTest, AClothFoldedOntoItselfStillHasNormals) {
    const auto cloth{MakeCloth()};
    AddObject(cloth, std::vector(SmallClothColumns * SmallClothRows, glm::vec3{1.f, 2.f, 3.f}));
    System->Update(Registry);
    for (const auto normal : GeometryOf(cloth).Normals) {
        EXPECT_VEC3_NEAR(normal, glm::vec3(0.f, 1.f, 0.f), 0.f);
    }
}

TEST_F(ParticleMeshSystemTest, TheBoxOfTheEntityFollowsTheCloth) {
    const auto cloth{MakeCloth(Transform{{1.f, 0.f, 0.f}})};
    AddObject(cloth, MakeParticles({1.f, 0.f, 0.f}, {0.5f, 0.f, 0.f}, {0.f, -0.5f, 0.25f}));
    System->Update(Registry);

    // In the space of the entity, as the box of every mesh node.
    const auto& box{Registry.get<BoundingBox>(cloth).Box};
    EXPECT_VEC3_NEAR(box.Min, glm::vec3(0.f, -1.f, 0.f), 1e-6f);
    EXPECT_VEC3_NEAR(box.Max, glm::vec3(2.f, 0.f, 0.5f), 1e-6f);
    const auto& bounds{Assets->Meshes.Get(Registry.get<ParticleMesh>(cloth).Shape)->Bounds};
    EXPECT_VEC3_NEAR(bounds.Min, box.Min, 0.f);
    EXPECT_VEC3_NEAR(bounds.Max, box.Max, 0.f);
}

TEST_F(ParticleMeshSystemTest, AClothOnAnEntityThatHasMeshesIsNotDrawn) {
    const auto cloth{MakeCloth()};
    const auto cube{Assets->Meshes.Add(MeshShapes::MakeBox(glm::vec3{1.f}))};
    MeshNodeFactory::AddMeshes(Registry, cloth, Assets->Meshes, std::array{MeshNodeFactory::MeshPart{.Shape = cube, .Look = Assets->Materials.Add({})}});
    AddObject(cloth, MakeParticles(glm::vec3{0.f}, {0.5f, 0.f, 0.f}, {0.f, 0.f, 0.5f}));
    System->Update(Registry);

    EXPECT_FALSE(Registry.all_of<ParticleMesh>(cloth));
    EXPECT_EQ(Registry.get<MeshNode>(cloth).Meshes.size(), 1u);
    EXPECT_EQ(Assets->Meshes.GetCount(), 1u);
    EXPECT_EQ(Assets->Meshes.Read(cube).Vertices, MeshShapes::MakeBox(glm::vec3{1.f}).Vertices);
}

TEST_F(ParticleMeshSystemTest, ShapesThatAreNotOfAClothAreSkipped) {
    const auto destroyed{MakeCloth()};
    Registry.destroy(destroyed);
    const auto notACloth{Registry.create()};
    TransformUtils::AddTransform(Registry, notACloth);
    // Its description says 5 by 3 particles.
    const auto otherSize{MakeCloth()};
    const auto particles{MakeParticles(glm::vec3{0.f}, {0.5f, 0.f, 0.f}, {0.f, 0.f, 0.5f})};
    AddObject(destroyed, particles);
    AddObject(notACloth, particles);
    AddObject(otherSize, MakeParticles(glm::vec3{0.f}, {0.5f, 0.f, 0.f}, {0.f, 0.f, 0.5f}, 4, 4));
    System->Update(Registry);

    EXPECT_FALSE(Registry.all_of<MeshNode>(notACloth));
    EXPECT_FALSE(Registry.all_of<MeshNode>(otherSize));
    EXPECT_EQ(Assets->Meshes.GetCount(), 0u);
}

TEST_F(ParticleMeshSystemTest, AClothWhoseDescriptionChangesKeepsItsMeshAsItWas) {
    const auto cloth{MakeCloth()};
    const auto particles{MakeParticles(glm::vec3{0.f}, {0.5f, 0.f, 0.f}, {0.f, 0.f, 0.5f})};
    AddObject(cloth, particles);
    System->Update(Registry);

    // The physics still simulates the particles it made: they are not the vertices of the grid that the description asks for now.
    Registry.get<Cloth>(cloth).Segments = {2, 2};
    Drawn = {};
    AddObject(cloth, MakeParticles(glm::vec3{9.f}, {0.5f, 0.f, 0.f}, {0.f, 0.f, 0.5f}));
    System->Update(Registry);
    EXPECT_EQ(GeometryOf(cloth).Vertices, particles);
    EXPECT_EQ(Assets->Meshes.GetCount(), 1u);
}

TEST_F(ParticleMeshSystemTest, AClothThatIsMadeAgainWithOtherSquaresGetsAnotherMesh) {
    const auto cloth{MakeCloth()};
    AddObject(cloth, MakeParticles(glm::vec3{0.f}, {0.5f, 0.f, 0.f}, {0.f, 0.f, 0.5f}));
    System->Update(Registry);
    ASSERT_EQ(GeometryOf(cloth).Vertices.size(), 15u);
    const auto meshBefore{MeshEntityOf(cloth)};

    // Another description, and the particles that the physics makes from it: 3 by 3.
    PhysicsFactory::AddCloth(Registry, cloth, {.Size = {1.f, 1.f}, .Segments = {2, 2}});
    const auto particles{MakeParticles(glm::vec3{9.f}, {0.5f, 0.f, 0.f}, {0.f, 0.f, 0.5f}, 3, 3)};
    Drawn = {};
    AddObject(cloth, particles);
    System->Update(Registry);
    EXPECT_EQ(GeometryOf(cloth).Vertices, particles);
    EXPECT_FALSE(Registry.valid(meshBefore));
    EXPECT_EQ(Registry.get<MeshNode>(cloth).Meshes.size(), 1u);
    EXPECT_EQ(Assets->Meshes.GetCount(), 1u) << "the mesh it had is released";

    // As large, with the same squares: the same mesh.
    const auto mesh{MeshEntityOf(cloth)};
    PhysicsFactory::AddCloth(Registry, cloth, {.Size = {4.f, 4.f}, .Segments = {2, 2}});
    System->Update(Registry);
    EXPECT_EQ(MeshEntityOf(cloth), mesh);
}

TEST_F(ParticleMeshSystemTest, TheMeshOfAClothGoesWithItsDescription) {
    const auto cloth{MakeCloth()};
    const auto other{MakeCloth()};
    const auto particles{MakeParticles(glm::vec3{0.f}, {0.5f, 0.f, 0.f}, {0.f, 0.f, 0.5f})};
    AddObject(cloth, particles);
    AddObject(other, particles);
    System->Update(Registry);
    ASSERT_EQ(Assets->Meshes.GetCount(), 2u);
    const auto mesh{MeshEntityOf(cloth)};

    Registry.remove<Cloth>(cloth);
    System->Update(Registry);
    EXPECT_FALSE((Registry.any_of<MeshNode, ParticleMesh>(cloth)));
    EXPECT_FALSE(Registry.valid(mesh));
    EXPECT_TRUE(Registry.valid(cloth)) << "its entity stays";
    EXPECT_EQ(Assets->Meshes.GetCount(), 1u);
    EXPECT_EQ(GeometryOf(other).Vertices, particles);
}

TEST_F(ParticleMeshSystemTest, WithoutShapesNothingHappens) {
    const auto cloth{MakeCloth()};
    System->Update(Registry);
    EXPECT_FALSE(Registry.all_of<MeshNode>(cloth));

    Registry.ctx().erase<DrawnParticles>();
    System->Update(Registry);
    EXPECT_FALSE(Registry.all_of<MeshNode>(cloth));
}

TEST_F(ParticleMeshSystemTest, TheMeshIsReleasedWithTheCloth) {
    const auto cloth{MakeCloth()};
    const auto other{MakeCloth()};
    const auto particles{MakeParticles(glm::vec3{0.f}, {0.5f, 0.f, 0.f}, {0.f, 0.f, 0.5f})};
    AddObject(cloth, particles);
    AddObject(other, particles);
    System->Update(Registry);
    ASSERT_EQ(Assets->Meshes.GetCount(), 2u);

    EntityUtils::DestroyHierarchy(Registry, cloth);
    EXPECT_EQ(Assets->Meshes.GetCount(), 1u);
    // The physics has not yet seen that it is gone: its shape is still there for one frame.
    System->Update(Registry);
    EXPECT_EQ(Assets->Meshes.GetCount(), 1u);
    EXPECT_EQ(GeometryOf(other).Vertices, particles);
}

// With the physics: what it writes is what is drawn.
TEST_F(ParticleMeshSystemTest, DrawsTheClothThatThePhysicsSimulates) {
    Registry.ctx().emplace<PhysicsSettings>();
    PhysicsSystem physics{Registry};
    const Transform transform{{1.f, 3.f, -2.f}, glm::angleAxis(glm::radians(30.f), glm::vec3{0.f, 1.f, 0.f})};
    const auto cloth{MakeCloth(transform, {.Size = {1.f, 1.f}, .Segments = {6, 6}})};

    for (int frame{0}; frame < 30; ++frame) {
        // Drawn at the end of each step: where the particles are now.
        Registry.ctx().insert_or_assign(FrameTime{.DeltaSeconds = 1.f / 60.f, .FixedSteps = 1, .FixedStepSeconds = 1.f / 60.f, .FixedStepAlpha = 1.f});
        physics.Update(Registry);
        System->Update(Registry);
        Transforms.Update(Registry);
    }

    const auto [first, count]{Registry.get<ParticleBody>(cloth).Particles};
    const auto particles{physics.GetSolver().GetPositions().subspan(first, count)};
    const auto& world{Registry.get<WorldTransform>(MeshEntityOf(cloth)).Value};
    const auto geometry{GeometryOf(cloth)};
    ASSERT_EQ(geometry.Vertices.size(), particles.size());
    float lowest{transform.Position.y};
    for (std::size_t i{0}; i < particles.size(); ++i) {
        EXPECT_VEC3_NEAR(world.TransformPosition(geometry.Vertices[i]), particles[i], 1e-5f) << i;
        EXPECT_NEAR(glm::length(geometry.Normals[i]), 1.f, 1e-5f) << i;
        lowest = std::min(lowest, particles[i].y);
    }
    EXPECT_LT(lowest, transform.Position.y - 0.3f) << "it hangs from its corners: the mesh is no longer the flat grid";
}

// The same when the cloth is an effect: what is read back from the GPU is what is drawn.
TEST_F(ParticleMeshSystemTest, DrawsTheClothThatIsAnEffect) {
    Registry.ctx().emplace<PhysicsSettings>();
    GpuParticleSolver solver{Device(), Paths::GetSpirvDirectory()};
    PhysicsEffectsSystem effects{Registry, solver};
    const Transform transform{{1.f, 3.f, -2.f}, glm::angleAxis(glm::radians(30.f), glm::vec3{0.f, 1.f, 0.f})};
    const auto cloth{MakeCloth(transform, {.Size = {1.f, 1.f}, .Segments = {6, 6}})};
    Registry.emplace<PhysicsEffectTag>(cloth);

    for (int frame{0}; frame < 30; ++frame) {
        Registry.ctx().insert_or_assign(FrameTime{.DeltaSeconds = 1.f / 60.f, .FixedSteps = 1, .FixedStepSeconds = 1.f / 60.f, .FixedStepAlpha = 1.f});
        effects.Update(Registry);
        System->Update(Registry);
        Transforms.Update(Registry);
    }

    const auto [first, count]{Registry.get<EffectBody>(cloth).Particles};
    const auto particles{solver.ReadPositions().subspan(first, count)};
    const auto& world{Registry.get<WorldTransform>(MeshEntityOf(cloth)).Value};
    const auto geometry{GeometryOf(cloth)};
    ASSERT_EQ(geometry.Vertices.size(), particles.size());
    float lowest{transform.Position.y};
    for (std::size_t i{0}; i < particles.size(); ++i) {
        EXPECT_VEC3_NEAR(world.TransformPosition(geometry.Vertices[i]), particles[i], 1e-5f) << i;
        EXPECT_NEAR(glm::length(geometry.Normals[i]), 1.f, 1e-5f) << i;
        lowest = std::min(lowest, particles[i].y);
    }
    EXPECT_LT(lowest, transform.Position.y - 0.3f) << "it hangs from its corners: the mesh is no longer the flat grid";
}

// ---------------------------------------------------------------------------------------------------------------------
// The cloths that are effects: the vertices are written on the GPU
// ---------------------------------------------------------------------------------------------------------------------

namespace {

// A grid of particles that is not flat, row after row, which goes on and waves with the time.
std::vector<glm::vec3> MakeWavyParticles(const float time, const uint32_t columns = SmallClothColumns, const uint32_t rows = SmallClothRows) {
    std::vector<glm::vec3> positions{};
    for (uint32_t row{0}; row < rows; ++row) {
        for (uint32_t column{0}; column < columns; ++column) {
            positions.emplace_back(0.5f * static_cast<float>(column) + 0.1f * time, 0.2f * std::sin(static_cast<float>(column + 2 * row) + time),
                                   0.5f * static_cast<float>(row) - 0.3f * time);
        }
    }
    return positions;
}

}

TEST_F(ParticleMeshSystemTest, TheVerticesOfAClothOnTheGpuAreTheOnesOfTheSameClothOnTheCpu) {
    // Turned, moved and with a non-uniform scale: the vertices are in the space of the entity.
    const Transform transform{{1.f, 3.f, -2.f}, glm::angleAxis(glm::radians(30.f), glm::vec3{0.f, 1.f, 0.f}), {2.f, 0.5f, 3.f}};
    const auto onCpu{MakeCloth(transform)};
    const auto onGpu{MakeCloth(transform)};
    const auto before{MakeWavyParticles(0.f)};
    const auto after{MakeWavyParticles(1.f)};
    // Drawn a quarter of the way from where the particles were to where they are. The GPU is told the two, relative to an origin.
    constexpr glm::vec3 origin{10.f, -5.f, 3.f};
    std::vector<glm::vec3> drawn{};
    std::vector<glm::vec3> relativeBefore{};
    std::vector<glm::vec3> relativeAfter{};
    for (auto i{0uz}; i < before.size(); ++i) {
        drawn.push_back(glm::mix(before[i], after[i], 0.25f));
        relativeBefore.push_back(before[i] - origin);
        relativeAfter.push_back(after[i] - origin);
    }
    AddObject(onCpu, drawn);
    AddEffect(onGpu, relativeAfter, relativeBefore);
    Effects.Alpha = 0.25f;
    Effects.Origin = origin;
    System->Update(Registry);

    const auto expected{GeometryOf(onCpu)};
    const auto geometry{GeometryOf(onGpu)};
    ASSERT_EQ(geometry.Vertices.size(), expected.Vertices.size());
    for (auto i{0uz}; i < expected.Vertices.size(); ++i) {
        // Measured: 1e-6 at most.
        EXPECT_VEC3_NEAR(geometry.Vertices[i], expected.Vertices[i], 1e-5f) << i;
        EXPECT_VEC3_NEAR(geometry.Normals[i], expected.Normals[i], 1e-4f) << i;
    }
    EXPECT_GT(std::abs(expected.Normals[0].x), 0.05f) << "not the flat grid";
}

TEST_F(ParticleMeshSystemTest, ClothsOfAnySizeOnTheGpuAndOnTheCpuAreEachWhereItsParticlesAre) {
    const auto small{MakeCloth()};
    const auto onCpu{MakeCloth()};
    // 130 particles: more than the 64 that a group of the shader moves.
    const auto large{MakeCloth(Transform{}, {.Size = {1.f, 1.f}, .Segments = {12, 9}})};
    const auto smallParticles{MakeWavyParticles(0.f)};
    const auto cpuParticles{MakeWavyParticles(3.f)};
    const auto largeParticles{MakeWavyParticles(5.f, 13, 10)};
    AddEffect(small, smallParticles, smallParticles);
    AddObject(onCpu, cpuParticles);
    AddEffect(large, largeParticles, largeParticles);
    System->Update(Registry);

    const auto isWhereItsParticlesAre{[&](const entt::entity cloth, const std::vector<glm::vec3>& particles) {
        const auto geometry{GeometryOf(cloth)};
        ASSERT_EQ(geometry.Vertices.size(), particles.size());
        for (auto i{0uz}; i < particles.size(); ++i) {
            EXPECT_VEC3_NEAR(geometry.Vertices[i], particles[i], 1e-6f) << i;
            EXPECT_NEAR(glm::length(geometry.Normals[i]), 1.f, 1e-5f) << i;
        }
    }};
    isWhereItsParticlesAre(small, smallParticles);
    isWhereItsParticlesAre(onCpu, cpuParticles);
    isWhereItsParticlesAre(large, largeParticles);
}

TEST_F(ParticleMeshSystemTest, AClothOnTheGpuFoldedOntoItselfStillHasNormals) {
    const auto cloth{MakeCloth()};
    const std::vector<glm::vec3> particles(SmallClothColumns * SmallClothRows, glm::vec3{1.f, 2.f, 3.f});
    AddEffect(cloth, particles, particles);
    System->Update(Registry);
    for (const auto normal : GeometryOf(cloth).Normals) {
        EXPECT_EQ(normal, glm::vec3(0.f, 1.f, 0.f));
    }
}

TEST_F(ParticleMeshSystemTest, EffectsThatAreNotOfAClothAreSkipped) {
    // A rope, or loose particles.
    const auto other{Registry.create()};
    // Its description is no longer the one its particles were made from.
    const auto changed{MakeCloth()};
    const auto cloth{MakeCloth()};
    const auto particles{MakeWavyParticles(0.f)};
    AddEffect(other, particles, particles);
    AddEffect(changed, MakeWavyParticles(0.f, 2, 2), MakeWavyParticles(0.f, 2, 2));
    AddEffect(cloth, particles, particles);
    System->Update(Registry);

    EXPECT_FALSE(Registry.all_of<ParticleMesh>(other));
    EXPECT_FALSE(Registry.all_of<ParticleMesh>(changed));
    const auto geometry{GeometryOf(cloth)};
    for (auto i{0uz}; i < particles.size(); ++i) {
        EXPECT_VEC3_NEAR(geometry.Vertices[i], particles[i], 1e-6f) << i;
    }
}

TEST_F(ParticleMeshSystemTest, TheBoxOfAClothOnTheGpuIsReadWhenTheGpuHasMadeIt) {
    const auto cloth{MakeCloth()};
    auto particles{MakeWavyParticles(0.f)};
    // A frame, at the end of which the GPU has done all it was asked.
    const auto frame{[&] {
        ClearEffects();
        AddEffect(cloth, particles, particles);
        System->Update(Registry);
        Device().FlushAndWait();
    }};
    frame();
    const Box expected{particles};
    // Written, but nothing waited for it: still the box of the flat grid the mesh was made as.
    const Box flat{BoundsOf(cloth)};
    EXPECT_EQ(flat.Min.y, 0.f);
    EXPECT_EQ(flat.Max.y, 0.f);
    ASSERT_GT(expected.Max.y, 0.1f);

    // Read in the next frame, and enlarged by how much it changed since the flat grid; from the one after, it is where the vertices are.
    const auto version{Assets->Meshes.GetBoundsVersion()};
    frame();
    EXPECT_NE(Assets->Meshes.GetBoundsVersion(), version) << "who keeps a copy of the boxes is told";
    EXPECT_LE(BoundsOf(cloth).Min.y, expected.Min.y);
    EXPECT_GE(BoundsOf(cloth).Max.y, expected.Max.y);
    frame();
    EXPECT_VEC3_NEAR(BoundsOf(cloth).Min, expected.Min, 1e-6f);
    EXPECT_VEC3_NEAR(BoundsOf(cloth).Max, expected.Max, 1e-6f);
    EXPECT_EQ(Registry.get<BoundingBox>(cloth).Box.Min, BoundsOf(cloth).Min);
    EXPECT_EQ(Registry.get<BoundingBox>(cloth).Box.Max, BoundsOf(cloth).Max);

    // It moves. When its box is read it has moved again: the box is larger by as much, on the sides it goes towards.
    for (auto& particle : particles) {
        particle += glm::vec3{0.1f, 0.f, -0.2f};
    }
    frame();
    frame();
    EXPECT_VEC3_NEAR(BoundsOf(cloth).Min, expected.Min + glm::vec3(0.1f, 0.f, -0.4f), 1e-5f);
    EXPECT_VEC3_NEAR(BoundsOf(cloth).Max, expected.Max + glm::vec3(0.2f, 0.f, -0.2f), 1e-5f);
    EXPECT_EQ(Registry.get<BoundingBox>(cloth).Box.Min, BoundsOf(cloth).Min);

    // Still again: the box of where it is.
    frame();
    EXPECT_VEC3_NEAR(BoundsOf(cloth).Min, expected.Min + glm::vec3(0.1f, 0.f, -0.2f), 1e-5f);
    EXPECT_VEC3_NEAR(BoundsOf(cloth).Max, expected.Max + glm::vec3(0.1f, 0.f, -0.2f), 1e-5f);
}

TEST_F(ParticleMeshSystemTest, TheBoxOfAClothOnTheGpuComesWithoutWaitingForIt) {
    const auto cloth{MakeCloth()};
    const auto particles{MakeWavyParticles(0.f)};
    const Box expected{particles};
    // Nobody waits for the GPU here: the box comes in the frame after the GPU has made it, whichever it is.
    auto frames{0};
    const auto isThere{[&] {
        return Registry.all_of<ParticleMesh>(cloth) && glm::distance(BoundsOf(cloth).Min, expected.Min) < 1e-6f &&
               glm::distance(BoundsOf(cloth).Max, expected.Max) < 1e-6f;
    }};
    for (; frames < 10000 && !isThere(); ++frames) {
        ClearEffects();
        AddEffect(cloth, particles, particles);
        System->Update(Registry);
        // The end of a frame: what was asked of the GPU is sent, not waited for.
        Device().Submit();
    }
    EXPECT_LT(frames, 10000);
    // The vertices are written in every frame, also in the ones whose box nobody asked for.
    const auto geometry{GeometryOf(cloth)};
    for (auto i{0uz}; i < particles.size(); ++i) {
        EXPECT_VEC3_NEAR(geometry.Vertices[i], particles[i], 1e-6f) << i;
    }
}

TEST_F(ParticleMeshSystemTest, TheBoxOfAClothThatIsGoneIsNotGivenToAnother) {
    const auto gone{MakeCloth()};
    const auto cloth{MakeCloth()};
    const auto goneParticles{MakeWavyParticles(0.f)};
    const auto particles{MakeParticles({10.f, 0.f, 0.f}, {0.5f, 0.f, 0.f}, {0.f, 0.3f, 0.5f})};
    AddEffect(gone, goneParticles, goneParticles);
    AddEffect(cloth, particles, particles);
    System->Update(Registry);
    Device().FlushAndWait();

    // While the boxes of the two are awaited.
    EntityUtils::DestroyHierarchy(Registry, gone);
    for (int frame{0}; frame < 2; ++frame) {
        ClearEffects();
        AddEffect(cloth, particles, particles);
        System->Update(Registry);
        Device().FlushAndWait();
    }
    const Box expected{particles};
    EXPECT_VEC3_NEAR(BoundsOf(cloth).Min, expected.Min, 1e-6f);
    EXPECT_VEC3_NEAR(BoundsOf(cloth).Max, expected.Max, 1e-6f);
}

// ---------------------------------------------------------------------------------------------------------------------
// The ropes
// ---------------------------------------------------------------------------------------------------------------------

namespace {

// The particles of a rope that is not straight, and that moves with the time.
std::vector<glm::vec3> MakeWavyRope(const float time, const uint32_t count) {
    std::vector<glm::vec3> positions{};
    for (uint32_t i{0}; i < count; ++i) {
        const auto along{0.1f * static_cast<float>(i)};
        positions.emplace_back(std::sin(3.f * along + time), -along, 0.5f * std::cos(2.f * along) + 0.1f * time);
    }
    return positions;
}

}

TEST_F(ParticleMeshSystemTest, ARopeGetsATubeAroundItsParticles) {
    constexpr Rope description{.Length = 1.f, .Segments = 9, .Radius = 0.05f};
    const Transform transform{{1.f, 2.f, 3.f}, glm::angleAxis(glm::radians(90.f), glm::vec3{0.f, 1.f, 0.f}), {2.f, 0.5f, 3.f}};
    const auto rope{MakeRope(transform, description)};
    const auto particles{MakeWavyRope(0.f, 10)};
    AddObject(rope, particles);
    System->Update(Registry);
    Transforms.Update(Registry);

    ASSERT_TRUE((Registry.all_of<MeshNode, ParticleMesh, BoundingBox>(rope)));
    const auto& world{Registry.get<WorldTransform>(MeshEntityOf(rope)).Value};
    const auto geometry{GeometryOf(rope)};
    ASSERT_EQ(geometry.Vertices.size(), VE::ParticleSurfaces::CountVertices(description));
    for (const auto vertex : geometry.Vertices) {
        // Half its thickness is in meters, whatever the scale of its entity.
        const auto position{world.TransformPosition(vertex)};
        const auto nearest{std::ranges::min(particles, {}, [&](const glm::vec3 particle) { return glm::distance(particle, position); })};
        EXPECT_NEAR(glm::distance(nearest, position), description.Radius, 1e-5f);
    }
    const auto* const material{Assets->Materials.Get(Registry.get<Material>(MeshEntityOf(rope)).Value)};
    ASSERT_NE(material, nullptr);
    EXPECT_FALSE(material->IsTwoSided) << "it is closed: its inside is never seen";
}

TEST_F(ParticleMeshSystemTest, TheTubeOfARopeOnTheGpuIsTheOneOfTheSameRopeOnTheCpu) {
    const Transform transform{{1.f, 3.f, -2.f}, glm::angleAxis(glm::radians(30.f), glm::vec3{0.f, 1.f, 0.f}), {2.f, 0.5f, 3.f}};
    constexpr glm::vec3 origin{10.f, -5.f, 3.f};
    // Of different lengths, written by the same call.
    const std::array descriptions{Rope{.Segments = 40, .Radius = 0.03f}, Rope{.Segments = 1, .Radius = 0.f}, Rope{.Segments = 150, .Radius = 0.01f}};
    std::array<entt::entity, 3> onCpu{};
    std::array<entt::entity, 3> onGpu{};
    for (auto i{0uz}; i < descriptions.size(); ++i) {
        onCpu[i] = MakeRope(transform, descriptions[i]);
        onGpu[i] = MakeRope(transform, descriptions[i]);
        auto before{MakeWavyRope(static_cast<float>(i), descriptions[i].Segments + 1)};
        auto after{MakeWavyRope(static_cast<float>(i) + 0.2f, descriptions[i].Segments + 1)};
        std::vector<glm::vec3> drawn{};
        for (auto particle{0uz}; particle < before.size(); ++particle) {
            drawn.push_back(glm::mix(before[particle], after[particle], 0.25f));
            before[particle] -= origin;
            after[particle] -= origin;
        }
        AddObject(onCpu[i], drawn);
        AddEffect(onGpu[i], after, before);
    }
    Effects.Alpha = 0.25f;
    Effects.Origin = origin;
    System->Update(Registry);

    for (auto rope{0uz}; rope < descriptions.size(); ++rope) {
        const auto expected{GeometryOf(onCpu[rope])};
        const auto geometry{GeometryOf(onGpu[rope])};
        ASSERT_EQ(geometry.Vertices.size(), expected.Vertices.size());
        EXPECT_EQ(geometry.Indices, expected.Indices);
        for (auto i{0uz}; i < expected.Vertices.size(); ++i) {
            ASSERT_VEC3_NEAR(geometry.Vertices[i], expected.Vertices[i], 1e-5f) << "rope " << rope << ", vertex " << i;
            ASSERT_VEC3_NEAR(geometry.Normals[i], expected.Normals[i], 1e-3f) << "rope " << rope << ", vertex " << i;
        }
    }
}

TEST_F(ParticleMeshSystemTest, ARopeThatBecomesAClothGetsItsMesh) {
    const auto entity{MakeRope(Transform{}, {.Segments = 14})};
    AddObject(entity, MakeWavyRope(0.f, 15));
    System->Update(Registry);
    ASSERT_EQ(GeometryOf(entity).Vertices.size(), VE::ParticleSurfaces::CountVertices(Rope{.Segments = 14}));

    // As many particles, on another surface.
    Registry.remove<Rope>(entity);
    PhysicsFactory::AddCloth(Registry, entity, SmallCloth);
    const auto particles{MakeWavyParticles(0.f)};
    Drawn = {};
    AddObject(entity, particles);
    System->Update(Registry);
    EXPECT_EQ(GeometryOf(entity).Vertices, particles);
    EXPECT_EQ(Assets->Meshes.GetCount(), 1u);

    Registry.remove<Cloth>(entity);
    System->Update(Registry);
    EXPECT_FALSE((Registry.any_of<MeshNode, ParticleMesh>(entity)));
    EXPECT_EQ(Assets->Meshes.GetCount(), 0u);
}

TEST_F(ParticleMeshSystemTest, TheBoxOfARopeHasItsThickness) {
    const auto onCpu{MakeRope(Transform{}, {.Segments = 3, .Radius = 0.1f})};
    const auto onGpu{MakeRope(Transform{}, {.Segments = 3, .Radius = 0.1f})};
    const std::vector<glm::vec3> particles{{0.f, 0.f, 0.f}, {0.f, -1.f, 0.f}, {0.f, -2.f, 0.f}, {0.f, -3.f, 0.f}};
    AddObject(onCpu, particles);
    for (int frame{0}; frame < 3; ++frame) {
        ClearEffects();
        AddEffect(onGpu, particles, particles);
        System->Update(Registry);
        Device().FlushAndWait();
    }
    for (const auto rope : {onCpu, onGpu}) {
        const auto& box{Registry.get<BoundingBox>(rope).Box};
        EXPECT_VEC3_NEAR(box.Min, glm::vec3(-0.1f, -3.1f, -0.1f), 1e-5f);
        EXPECT_VEC3_NEAR(box.Max, glm::vec3(0.1f, 0.1f, 0.1f), 1e-5f);
    }
}

TEST_F(ParticleMeshSystemTest, DrawsTheRopeThatThePhysicsSimulates) {
    Registry.ctx().emplace<PhysicsSettings>();
    PhysicsSystem physics{Registry};
    const auto rope{MakeRope(Transform{{0.f, 5.f, 0.f}}, {.Length = 2.f, .Segments = 20})};
    for (int frame{0}; frame < 30; ++frame) {
        Registry.ctx().insert_or_assign(FrameTime{.DeltaSeconds = 1.f / 60.f, .FixedSteps = 1, .FixedStepSeconds = 1.f / 60.f, .FixedStepAlpha = 1.f});
        physics.Update(Registry);
        System->Update(Registry);
    }
    // Straight as it was made, then it swings down.
    const auto& box{Registry.get<BoundingBox>(rope).Box};
    EXPECT_LT(box.Min.y, -0.5f);
    EXPECT_GT(box.Min.y, -2.1f);
}

TEST_F(ParticleMeshSystemTest, AnEntityWithoutSizeAlongAnAxisHasAFlatMesh) {
    // As a flat node of a model.
    const Transform flat{{0.f, 0.f, 0.f}, glm::quat{0.f, 0.f, 0.f, 1.f}, {2.f, 0.f, 1.f}};
    const auto cloth{MakeCloth(flat)};
    const auto rope{MakeRope(flat, {.Segments = 2, .Radius = 0.1f})};
    const auto effect{MakeRope(flat, {.Segments = 2, .Radius = 0.1f})};
    // A slope, which is seen from above as if it lay down.
    AddObject(cloth, MakeParticles({0.f, 1.f, 0.f}, {1.f, 0.5f, 0.f}, {0.f, 0.f, 1.f}));
    const std::vector<glm::vec3> particles{{0.f, 1.f, 0.f}, {1.f, 1.f, 0.f}, {2.f, 1.f, 0.f}};
    AddObject(rope, particles);
    AddEffect(effect, particles, particles);
    System->Update(Registry);
    for (const auto entity : {cloth, rope, effect}) {
        const auto geometry{GeometryOf(entity)};
        for (auto vertex{0uz}; vertex < geometry.Vertices.size(); ++vertex) {
            // Exactly: whatever is written there, the scale of the entity makes it 0.
            ASSERT_EQ(geometry.Vertices[vertex].y, 0.f);
            // What is flat faces the axis that it is flat along, or it would have no light: see ToWorldNormal() in SceneInstances.glsl.
            ASSERT_NEAR(std::abs(geometry.Normals[vertex].y), 1.f, 1e-5f);
        }
    }
}
