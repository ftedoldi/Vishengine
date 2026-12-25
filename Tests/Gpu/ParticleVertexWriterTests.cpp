// Who writes the vertices of the cloths and of the ropes on the GPU, alone: with buffers made here in place of the ones of the physics and of the
// meshes. What it writes for a cloth is tested where it is used (ParticleMeshSystemTests).

#include "Support/GlmTesting.h"
#include "Support/GpuTest.h"

#include "AssetStores/MeshStore.h"
#include "Platform/Gpu/GpuBuffer.h"
#include "Platform/Gpu/GpuCommands.h"
#include "Platform/Gpu/GpuDevice.h"
#include "Platform/Paths.h"
#include "Rendering/ParticleVertexWriter.h"

#include <entt/entt.hpp>

#include <memory>
#include <span>
#include <vector>

namespace {

constexpr std::size_t BufferCount{5};

class ParticleVertexWriterTest : public GpuTest {
protected:
    void SetUp() override {
        GpuTest::SetUp();
        if (IsSkipped()) {
            return;
        }
        Writer = std::make_unique<ParticleVertexWriter>(Device(), Paths::GetSpirvDirectory(), "ClothVertices.spv");
        for (auto buffer{0uz}; buffer < BufferCount; ++buffer) {
            Buffers.emplace_back(Device(), GpuBufferUsage::Storage);
        }
    }

    // The particles are there, and were there before: one after the other. As many vertices, anywhere.
    void SetParticles(const std::vector<glm::vec3>& positions) {
        std::vector<glm::vec4> particles{};
        particles.reserve(positions.size());
        for (const auto position : positions) {
            particles.emplace_back(position, 1.f);
        }
        for (const auto buffer : {0uz, 1uz}) {
            Buffers[buffer].SetData(particles);
        }
        const std::vector<glm::vec3> nowhere(positions.size(), glm::vec3{-1000.f});
        for (const auto buffer : {2uz, 3uz}) {
            Buffers[buffer].SetData(nowhere);
        }
        // A mesh for each particle at the most.
        Buffers[4].SetData(std::vector<VE::Mesh::BoundsData>(positions.size()));
    }

    void Write(const std::vector<WrittenObject>& cloths, const std::vector<entt::entity>& owners) {
        Writer->Write(cloths, owners, 4, {.Positions = Buffers[0], .PreviousPositions = Buffers[1], .Alpha = 1.f}, {.Positions = Buffers[2], .Normals = Buffers[3], .MeshBounds = Buffers[4]});
    }

    std::vector<glm::vec3> ReadVertices(const std::size_t count) {
        std::vector<glm::vec3> vertices(count);
        Device().GetCommands().Read(Buffers[2], 0, std::as_writable_bytes(std::span{vertices}));
        return vertices;
    }

    std::vector<VE::Mesh::BoundsData> ReadMeshBounds(const std::size_t count) {
        std::vector<VE::Mesh::BoundsData> bounds(count);
        Buffers[4].Read(0, bounds);
        return bounds;
    }

    std::unique_ptr<ParticleVertexWriter> Writer{};

    // Where the particles are, where they were, the positions and the normals of the vertices, the boxes of the meshes.
    std::vector<GpuBuffer> Buffers{};
};

// A square of four particles, flat, from corner.
std::vector<glm::vec3> MakeSquare(const glm::vec3 corner) {
    return {corner, corner + glm::vec3{1.f, 0.f, 0.f}, corner + glm::vec3{0.f, 0.f, 1.f}, corner + glm::vec3{1.f, 0.f, 1.f}};
}

}

TEST_F(ParticleVertexWriterTest, MoreClothsThanADispatchHasRowsAreAllWritten) {
    // 70,000 cloths of a single particle: a dispatch has at most 65,535 rows of invocations.
    constexpr uint32_t count{70000};
    std::vector<glm::vec3> particles{};
    std::vector<WrittenObject> cloths{};
    std::vector<entt::entity> owners{};
    for (uint32_t i{0}; i < count; ++i) {
        particles.emplace_back(static_cast<float>(i), -0.5f * static_cast<float>(i), 3.f);
        // The vertices in the opposite order: each cloth has its own place.
        cloths.push_back({.FirstParticle = i, .ParticleCount = 1, .Columns = 1, .BaseVertex = count - 1 - i, .MeshIndex = (i + 7) % count});
        owners.push_back(entt::entity{i});
    }
    SetParticles(particles);
    Write(cloths, owners);
    Device().FlushAndWait();

    const auto vertices{ReadVertices(count)};
    const auto meshBounds{ReadMeshBounds(count)};
    const auto bounds{Writer->TakeBounds()};
    ASSERT_EQ(bounds.size(), count);
    for (uint32_t i{0}; i < count; ++i) {
        ASSERT_EQ(vertices[count - 1 - i], particles[i]) << "cloth " << i;
        ASSERT_EQ(bounds[i].Owner, owners[i]) << "cloth " << i;
        ASSERT_EQ(bounds[i].Bounds.Min, particles[i]) << "cloth " << i;
        ASSERT_EQ(bounds[i].Bounds.Max, particles[i]) << "cloth " << i;
        ASSERT_EQ(glm::vec3{meshBounds[(i + 7) % count].Min}, particles[i]) << "cloth " << i;
        ASSERT_EQ(glm::vec3{meshBounds[(i + 7) % count].Max}, particles[i]) << "cloth " << i;
    }
}

TEST_F(ParticleVertexWriterTest, TheBoxesThatComeAreTheOnesOfTheCallThatAskedForThem) {
    auto particles{MakeSquare({0.f, 0.f, 0.f})};
    particles.append_range(MakeSquare({10.f, 1.f, -5.f}));
    particles.append_range(MakeSquare({-20.f, -2.f, 7.f}));
    SetParticles(particles);
    const std::vector<WrittenObject> two{{.FirstParticle = 0, .ParticleCount = 4, .Columns = 2, .BaseVertex = 0},
                                                    {.FirstParticle = 4, .ParticleCount = 4, .Columns = 2, .BaseVertex = 4}};
    const std::vector<WrittenObject> another{{.FirstParticle = 8, .ParticleCount = 4, .Columns = 2, .BaseVertex = 8}};
    const std::vector owners{entt::entity{7}, entt::entity{3}};
    const std::vector otherOwners{entt::entity{5}};

    Write(two, owners);
    // While the boxes of the first call are still to come: this one asks for none, and writes its vertices all the same.
    Write(another, otherOwners);
    Device().FlushAndWait();
    {
        const auto bounds{Writer->TakeBounds()};
        ASSERT_EQ(bounds.size(), 2u);
        EXPECT_EQ(bounds[0].Owner, entt::entity{7});
        EXPECT_EQ(bounds[0].Bounds.Min, glm::vec3(0.f, 0.f, 0.f));
        EXPECT_EQ(bounds[0].Bounds.Max, glm::vec3(1.f, 0.f, 1.f));
        EXPECT_EQ(bounds[1].Owner, entt::entity{3});
        EXPECT_EQ(bounds[1].Bounds.Min, glm::vec3(10.f, 1.f, -5.f));
        EXPECT_EQ(bounds[1].Bounds.Max, glm::vec3(11.f, 1.f, -4.f));
    }
    EXPECT_EQ(ReadVertices(12)[11], glm::vec3(-19.f, -2.f, 8.f));
    EXPECT_TRUE(Writer->TakeBounds().empty()) << "taken once";

    // None are awaited any more: the next call asks for its own.
    Write(another, otherOwners);
    Device().FlushAndWait();
    const auto bounds{Writer->TakeBounds()};
    ASSERT_EQ(bounds.size(), 1u);
    EXPECT_EQ(bounds[0].Owner, entt::entity{5});
    EXPECT_EQ(bounds[0].Bounds.Min, glm::vec3(-20.f, -2.f, 7.f));
    EXPECT_EQ(bounds[0].Bounds.Max, glm::vec3(-19.f, -2.f, 8.f));
}

TEST_F(ParticleVertexWriterTest, TheBoxOfAMeshIsTheOneOfTheVerticesOfTheSameWrite) {
    auto particles{MakeSquare({-3.f, 2.f, 0.5f})};
    SetParticles(particles);
    const std::vector<WrittenObject> cloth{{.FirstParticle = 0, .ParticleCount = 4, .Columns = 2, .BaseVertex = 0, .MeshIndex = 2}};
    // Each time, also while the boxes that come back are still the ones of the first.
    for (int frame{0}; frame < 4; ++frame) {
        for (auto& particle : particles) {
            particle += glm::vec3{1.f, -0.5f, 0.25f};
        }
        SetParticles(particles);
        Write(cloth, {entt::entity{1}});
        const auto bounds{ReadMeshBounds(4)[2]};
        EXPECT_EQ(glm::vec3{bounds.Min}, particles.front()) << frame;
        EXPECT_EQ(glm::vec3{bounds.Max}, particles.back()) << frame;
    }
}

TEST_F(ParticleVertexWriterTest, WithoutClothsNothingIsAskedOfTheGpu) {
    Write({}, {});
    Device().FlushAndWait();
    EXPECT_TRUE(Writer->TakeBounds().empty());
}
