// Who writes the vertices of the cloths on the GPU, alone: with buffers made here in place of the ones of the physics and of the
// meshes. What it writes for a cloth is tested where it is used (ClothMeshSystemTests).

#include "Support/GlmTesting.h"
#include "Support/OpenGLTest.h"

#include "Platform/Paths.h"
#include "RenderingComponents/ClothVertexWriter.h"

#include <entt/entt.hpp>

#include <array>
#include <memory>
#include <vector>

namespace {

class ClothVertexWriterTest : public OpenGLTest {
protected:
    void SetUp() override {
        OpenGLTest::SetUp();
        if (!HasOpenGL()) {
            return;
        }
        Writer = std::make_unique<ClothVertexWriter>(Paths::GetShadersDirectory());
        glCreateBuffers(static_cast<GLsizei>(Buffers.size()), Buffers.data());
    }

    // The particles are there, and were there before: one after the other. As many vertices, anywhere.
    void SetParticles(const std::vector<glm::vec3>& positions) {
        std::vector<glm::vec4> particles{};
        for (const auto position : positions) {
            particles.emplace_back(position, 1.f);
        }
        for (const auto buffer : {Buffers[0], Buffers[1]}) {
            glNamedBufferData(buffer, static_cast<GLsizeiptr>(particles.size() * sizeof(glm::vec4)), particles.data(), GL_DYNAMIC_DRAW);
        }
        const std::vector<glm::vec3> nowhere(positions.size(), glm::vec3{-1000.f});
        for (const auto buffer : {Buffers[2], Buffers[3]}) {
            glNamedBufferData(buffer, static_cast<GLsizeiptr>(nowhere.size() * sizeof(glm::vec3)), nowhere.data(), GL_DYNAMIC_DRAW);
        }
    }

    void Write(const std::vector<ClothVertexWriter::Cloth>& cloths, const std::vector<entt::entity>& owners) {
        Writer->Write(cloths, owners, {.Positions = Buffers[0], .PreviousPositions = Buffers[1], .Alpha = 1.f}, {.Positions = Buffers[2], .Normals = Buffers[3]});
    }

    std::vector<glm::vec3> ReadVertices(const std::size_t count) {
        std::vector<glm::vec3> vertices(count);
        glGetNamedBufferSubData(Buffers[2], 0, static_cast<GLsizeiptr>(count * sizeof(glm::vec3)), vertices.data());
        return vertices;
    }

    std::unique_ptr<ClothVertexWriter> Writer{};

    // Where the particles are, where they were, the positions and the normals of the vertices.
    std::array<GLuint, 4> Buffers{};
};

// A square of four particles, flat, from corner.
std::vector<glm::vec3> MakeSquare(const glm::vec3 corner) {
    return {corner, corner + glm::vec3{1.f, 0.f, 0.f}, corner + glm::vec3{0.f, 0.f, 1.f}, corner + glm::vec3{1.f, 0.f, 1.f}};
}

}

TEST_F(ClothVertexWriterTest, MoreClothsThanADispatchHasRowsAreAllWritten) {
    // 70,000 cloths of a single particle: a dispatch has at most 65,535 rows of invocations.
    constexpr uint32_t count{70000};
    std::vector<glm::vec3> particles{};
    std::vector<ClothVertexWriter::Cloth> cloths{};
    std::vector<entt::entity> owners{};
    for (uint32_t i{0}; i < count; ++i) {
        particles.emplace_back(static_cast<float>(i), -0.5f * static_cast<float>(i), 3.f);
        // The vertices in the opposite order: each cloth has its own place.
        cloths.push_back({.FirstParticle = i, .VertexCount = 1, .Columns = 1, .BaseVertex = count - 1 - i});
        owners.push_back(entt::entity{i});
    }
    SetParticles(particles);
    Write(cloths, owners);
    glFinish();

    const auto vertices{ReadVertices(count)};
    const auto bounds{Writer->TakeBounds()};
    ASSERT_EQ(bounds.size(), count);
    for (uint32_t i{0}; i < count; ++i) {
        ASSERT_EQ(vertices[count - 1 - i], particles[i]) << "cloth " << i;
        ASSERT_EQ(bounds[i].Owner, owners[i]) << "cloth " << i;
        ASSERT_EQ(bounds[i].Bounds.Min, particles[i]) << "cloth " << i;
        ASSERT_EQ(bounds[i].Bounds.Max, particles[i]) << "cloth " << i;
    }
}

TEST_F(ClothVertexWriterTest, TheBoxesThatComeAreTheOnesOfTheCallThatAskedForThem) {
    auto particles{MakeSquare({0.f, 0.f, 0.f})};
    particles.append_range(MakeSquare({10.f, 1.f, -5.f}));
    particles.append_range(MakeSquare({-20.f, -2.f, 7.f}));
    SetParticles(particles);
    const std::vector<ClothVertexWriter::Cloth> two{{.FirstParticle = 0, .VertexCount = 4, .Columns = 2, .BaseVertex = 0},
                                                    {.FirstParticle = 4, .VertexCount = 4, .Columns = 2, .BaseVertex = 4}};
    const std::vector<ClothVertexWriter::Cloth> another{{.FirstParticle = 8, .VertexCount = 4, .Columns = 2, .BaseVertex = 8}};
    const std::vector owners{entt::entity{7}, entt::entity{3}};
    const std::vector otherOwners{entt::entity{5}};

    Write(two, owners);
    // While the boxes of the first call are still to come: this one asks for none, and writes its vertices all the same.
    Write(another, otherOwners);
    glFinish();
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
    glFinish();
    const auto bounds{Writer->TakeBounds()};
    ASSERT_EQ(bounds.size(), 1u);
    EXPECT_EQ(bounds[0].Owner, entt::entity{5});
    EXPECT_EQ(bounds[0].Bounds.Min, glm::vec3(-20.f, -2.f, 7.f));
    EXPECT_EQ(bounds[0].Bounds.Max, glm::vec3(-19.f, -2.f, 8.f));
}

TEST_F(ClothVertexWriterTest, WithoutClothsNothingIsAskedOfTheGpu) {
    Write({}, {});
    glFinish();
    EXPECT_TRUE(Writer->TakeBounds().empty());
}
