#include "Support/GlmTesting.h"
#include "Support/LogTesting.h"
#include "Support/OpenGLTest.h"
#include "Support/TempDirectory.h"

#include "Platform/Paths.h"
#include "Shaders/GlslShaders/Bindings.h"
#include "Shaders/Shader.h"

#include <gmock/gmock.h>

#include <array>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using testing::IsEmpty;

namespace {

constexpr const char* VertexSource{R"(#version 460 core
uniform mat4 Matrix;
uniform vec3 Vector3;
void main() { gl_Position = Matrix * vec4(Vector3, 1.0); }
)"};

constexpr const char* FragmentSource{R"(#version 460 core
out vec4 FragColor;
uniform vec4 Vector4;
uniform vec4 Quaternion;
uniform float Float;
uniform int Int;
uniform bool Bool;
void main() { FragColor = Vector4 + Quaternion + vec4(Float) + vec4(Int) + (Bool ? vec4(1.0) : vec4(0.0)); }
)"};

// The blocks PushConstants of the compute shaders of two tests below (std140).
struct SumConstants {
    std::array<glm::vec4, 2> Values{};
    uint32_t Factor{};
};

struct SlotConstants {
    uint32_t Slot{};
    uint32_t Value{};
};

// The sources of the tests say PUSH_BINDING where the block PushConstants is: the number where Shader::SetPushConstants binds its buffer.
std::string WithPushBinding(std::string source) {
    constexpr std::string_view placeholder{"PUSH_BINDING"};
    source.replace(source.find(placeholder), placeholder.size(), std::to_string(VE::Bindings::PushConstantsBinding));
    return source;
}

class ShaderTest : public OpenGLTest {
protected:
    void SetUp() override {
        OpenGLTest::SetUp();
        Log::Clear();
    }

    std::unique_ptr<Shader> MakeShader(const std::string& vertexSource, const std::string& fragmentSource) {
        return std::make_unique<Shader>(Directory.Write("vertex.glsl", vertexSource), Directory.Write("fragment.glsl", fragmentSource));
    }

    static GLuint ProgramOf(const Shader& shader) {
        shader.UseProgram();
        GLint program{};
        glGetIntegerv(GL_CURRENT_PROGRAM, &program);
        return static_cast<GLuint>(program);
    }

    TempDirectory Directory{};
};

}

TEST_F(ShaderTest, CompilesAndLinks) {
    const auto shader{MakeShader(VertexSource, FragmentSource)};
    EXPECT_THAT(LogTesting::Messages(LogLevel::Error), IsEmpty());
    EXPECT_NE(ProgramOf(*shader), 0u);
}

TEST_F(ShaderTest, AcceptsSourcesWithAUtf8ByteOrderMark) {
    const std::string bom{"\xEF\xBB\xBF"};
    const auto shader{MakeShader(bom + VertexSource, bom + FragmentSource)};
    EXPECT_THAT(LogTesting::Messages(LogLevel::Error), IsEmpty());
}

TEST_F(ShaderTest, MissingFilesThrow) {
    const auto existing{Directory.Write("vertex.glsl", VertexSource)};
    const auto missing{Directory.Path() / "missing.glsl"};
    EXPECT_THROW((Shader{missing, existing}), std::runtime_error);
    EXPECT_THROW((Shader{existing, missing}), std::runtime_error);
}

TEST_F(ShaderTest, CompilationErrorsThrowWithTheFile) {
    EXPECT_THAT([&] { MakeShader("#version 460 core\nthis is not glsl", FragmentSource); },
                testing::ThrowsMessage<std::runtime_error>(testing::AllOf(testing::HasSubstr("Shader compilation failed"), testing::HasSubstr("vertex.glsl"))));
}

TEST_F(ShaderTest, LinkErrorsThrow) {
    EXPECT_THAT([&] {
        MakeShader("#version 460 core\nout vec3 Value;\nvoid main() { Value = vec3(0); gl_Position = vec4(0); }",
                   "#version 460 core\nin vec4 Value;\nout vec4 FragColor;\nvoid main() { FragColor = Value; }");
    }, testing::ThrowsMessage<std::runtime_error>(testing::HasSubstr("Shader program linking failed")));
}

TEST_F(ShaderTest, EmptySourcesThrow) {
    EXPECT_THROW(MakeShader("", ""), std::runtime_error);
}

TEST_F(ShaderTest, ComputeShadersCanBeDispatched) {
    const Shader shader{Directory.Write("compute.glsl", WithPushBinding(R"(#version 460 core
layout (local_size_x = 1) in;
layout (std430, binding = 0) buffer Output { vec4 result; };
layout (std140, binding = PUSH_BINDING) uniform PushConstants { vec4 Values[2]; uint Factor; };
void main() { result = (Values[0] + Values[1]) * float(Factor); }
)")).string()};
    EXPECT_THAT(LogTesting::Messages(LogLevel::Error), IsEmpty());

    GLuint buffer{};
    glCreateBuffers(1, &buffer);
    glNamedBufferData(buffer, 16, nullptr, GL_DYNAMIC_DRAW);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, buffer);
    shader.UseProgram();
    shader.SetPushConstants(SumConstants{.Values = {glm::vec4{1.f, 2.f, 3.f, 4.f}, glm::vec4{10.f, 20.f, 30.f, 40.f}}, .Factor = 3});
    glDispatchCompute(1, 1, 1);
    glMemoryBarrier(GL_BUFFER_UPDATE_BARRIER_BIT);
    glm::vec4 result{};
    glGetNamedBufferSubData(buffer, 0, 16, &result);
    EXPECT_EQ(result, glm::vec4(33.f, 66.f, 99.f, 132.f));
    glDeleteBuffers(1, &buffer);
}

TEST_F(ShaderTest, EachDispatchReadsThePushConstantsSetBeforeIt) {
    const Shader shader{Directory.Write("compute.glsl", WithPushBinding(R"(#version 460 core
layout (local_size_x = 1) in;
layout (std430, binding = 0) buffer Output { uint results[]; };
layout (std140, binding = PUSH_BINDING) uniform PushConstants { uint Slot; uint Value; };
void main() { results[Slot] = Value; }
)"))};
    EXPECT_THAT(LogTesting::Messages(LogLevel::Error), IsEmpty());

    constexpr uint32_t dispatchCount{8};
    GLuint buffer{};
    glCreateBuffers(1, &buffer);
    glNamedBufferData(buffer, dispatchCount * sizeof(uint32_t), nullptr, GL_DYNAMIC_DRAW);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, buffer);
    shader.UseProgram();
    // All of them are queued before the GPU runs any: each must still find its own numbers.
    for (uint32_t slot{0}; slot < dispatchCount; ++slot) {
        shader.SetPushConstants(SlotConstants{.Slot = slot, .Value = 100 + slot});
        glDispatchCompute(1, 1, 1);
    }
    glMemoryBarrier(GL_BUFFER_UPDATE_BARRIER_BIT);
    std::array<uint32_t, dispatchCount> results{};
    glGetNamedBufferSubData(buffer, 0, sizeof(results), results.data());
    EXPECT_THAT(results, testing::ElementsAre(100u, 101u, 102u, 103u, 104u, 105u, 106u, 107u));
    glDeleteBuffers(1, &buffer);
}

TEST_F(ShaderTest, ComputeShaderProblemsAreReported) {
    EXPECT_THROW(Shader{Directory.Path() / "missing.glsl"}, std::runtime_error);
    EXPECT_THROW(Shader{Directory.Write("compute.glsl", "#version 460 core\nthis is not glsl")}, std::runtime_error);
}

TEST_F(ShaderTest, ReleasesTheProgram) {
    auto shader{MakeShader(VertexSource, FragmentSource)};
    const auto program{ProgramOf(*shader)};
    EXPECT_EQ(glIsProgram(program), GL_TRUE);
    glUseProgram(0);
    shader.reset();
    EXPECT_EQ(glIsProgram(program), GL_FALSE);
}

// ---------------------------------------------------------------------------------------------------------------------
// The shaders of the engine
// ---------------------------------------------------------------------------------------------------------------------
// Files that include files
// ---------------------------------------------------------------------------------------------------------------------

TEST_F(ShaderTest, AnIncludedFileTakesThePlaceOfTheLineThatNamesIt) {
    static_cast<void>(Directory.Write("double.glsl", "float Double(const float value) { return 2.0 * value; }\n"));
    // And a file that includes another one.
    static_cast<void>(Directory.Write("quadruple.glsl", "#include \"double.glsl\"\nfloat Quadruple(const float value) { return Double(Double(value)); }\n"));
    const Shader shader{Directory.Write("compute.glsl", R"(#version 460 core
layout (local_size_x = 1) in;
layout (std430, binding = 0) buffer Output { vec4 result; };
    #include "quadruple.glsl"
void main() { result = vec4(Double(1.0), Quadruple(1.0), 0.0, 0.0); }
)")};
    EXPECT_THAT(LogTesting::Messages(LogLevel::Error), IsEmpty());

    GLuint buffer{};
    glCreateBuffers(1, &buffer);
    glNamedBufferData(buffer, 16, nullptr, GL_DYNAMIC_DRAW);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, buffer);
    shader.UseProgram();
    glDispatchCompute(1, 1, 1);
    glMemoryBarrier(GL_BUFFER_UPDATE_BARRIER_BIT);
    glm::vec4 result{};
    glGetNamedBufferSubData(buffer, 0, 16, &result);
    EXPECT_EQ(result, glm::vec4(2.f, 4.f, 0.f, 0.f));
    glDeleteBuffers(1, &buffer);
}

TEST_F(ShaderTest, AnErrorIsAtTheLineOfItsOwnFile) {
    // The compiler numbers the files: 0 the one that is compiled, 1 the first that it includes. It writes 0:6 or 0(6).
    static_cast<void>(Directory.Write("fine.glsl", "float One() { return 1.0; }\nfloat Two() { return 2.0; }\n"));
    const auto main{Directory.Write("compute.glsl", R"(#version 460 core
layout (local_size_x = 1) in;
#include "fine.glsl"
void main() {
    float value = One();
    this is not glsl;
}
)")};
    EXPECT_THAT([&] { const Shader shader{main}; },
                testing::ThrowsMessage<std::runtime_error>(testing::AnyOf(testing::HasSubstr("0:6"), testing::HasSubstr("0(6)"))));

    static_cast<void>(Directory.Write("broken.glsl", "float One() { return 1.0; }\nthis is not glsl;\n"));
    const auto including{Directory.Write("including.glsl", R"(#version 460 core
layout (local_size_x = 1) in;

#include "broken.glsl"
void main() {}
)")};
    EXPECT_THAT([&] { const Shader shader{including}; },
                testing::ThrowsMessage<std::runtime_error>(testing::AnyOf(testing::HasSubstr("1:2"), testing::HasSubstr("1(2)"))));
}

TEST_F(ShaderTest, IncludesThatCannotBeReadThrow) {
    const auto including{[&](const char* const line) {
        return Directory.Write("compute.glsl", std::string{"#version 460 core\nlayout (local_size_x = 1) in;\n"} + line + "\nvoid main() {}\n");
    }};
    EXPECT_THAT([&] { const Shader shader{including("#include \"missing.glsl\"")}; },
                testing::ThrowsMessage<std::runtime_error>(testing::HasSubstr("missing.glsl")));
    EXPECT_THAT([&] { const Shader shader{including("#include missing.glsl")}; },
                testing::ThrowsMessage<std::runtime_error>(testing::HasSubstr("between quotes")));
    // A file that includes itself would never end.
    EXPECT_THAT([&] { const Shader shader{including("#include \"compute.glsl\"")}; },
                testing::ThrowsMessage<std::runtime_error>(testing::HasSubstr("includes itself")));
}

// ---------------------------------------------------------------------------------------------------------------------

// A block of the shaders that the engine binds a buffer to: GL_UNIFORM_BLOCK or GL_SHADER_STORAGE_BLOCK.
struct EngineBlock {
    GLenum Interface{};
    const char* Name{};
    GLint Binding{};
};

// Where a member of a block is: the C++ structure that fills it must have it at the same offset. Interface: GL_UNIFORM for
// a uniform block, GL_BUFFER_VARIABLE for a storage block.
struct EngineBlockMember {
    GLenum Interface{};
    const char* Name{};
    GLint Offset{};
};

// A sampler and the unit that the engine binds its texture to.
struct EngineSampler {
    const char* Name{};
    GLint Unit{};
};

struct EngineShader {
    const char* Name{};
    const char* Vertex{};
    const char* Fragment{};
    // Where the engine binds its textures: a typo in a name, or a unit that is not the one of the C++ code, would go unseen.
    std::vector<EngineSampler> Samplers{};
    std::vector<EngineBlock> Blocks{};
    std::vector<EngineBlockMember> Members{};
};

class EngineShaders : public ShaderTest, public testing::WithParamInterface<EngineShader> {};

TEST_P(EngineShaders, CompileAndDeclareTheUniformsUsedByTheEngine) {
    const auto basePath{Paths::GetShadersDirectory().string() + "/"};
    const Shader shader{basePath + GetParam().Vertex, basePath + GetParam().Fragment};
    EXPECT_THAT(LogTesting::Messages(LogLevel::Error), IsEmpty());

    const auto program{ProgramOf(shader)};
    for (const auto& [name, unit] : GetParam().Samplers) {
        const auto location{glGetUniformLocation(program, name)};
        ASSERT_NE(location, -1) << name;
        GLint value{-1};
        glGetUniformiv(program, location, &value);
        EXPECT_EQ(value, unit) << name;
    }
    for (const auto& [interface, name, binding] : GetParam().Blocks) {
        const auto index{glGetProgramResourceIndex(program, interface, name)};
        ASSERT_NE(index, GL_INVALID_INDEX) << name;
        constexpr GLenum property{GL_BUFFER_BINDING};
        GLint value{-1};
        glGetProgramResourceiv(program, interface, index, 1, &property, 1, nullptr, &value);
        EXPECT_EQ(value, binding) << name;
    }
    for (const auto& [interface, name, offset] : GetParam().Members) {
        const auto index{glGetProgramResourceIndex(program, interface, name)};
        ASSERT_NE(index, GL_INVALID_INDEX) << name;
        constexpr GLenum property{GL_OFFSET};
        GLint value{-1};
        glGetProgramResourceiv(program, interface, index, 1, &property, 1, nullptr, &value);
        EXPECT_EQ(value, offset) << name;
    }
}

TEST_F(ShaderTest, TheCullingShaderCompiles) {
    const Shader shader{Paths::GetShadersDirectory() / "CullInstances.glsl"};
    EXPECT_THAT(LogTesting::Messages(LogLevel::Error), IsEmpty());
    const auto program{ProgramOf(shader)};
    // The block is where Shader::SetPushConstants binds its buffer, and its members are where CullConstants (GpuScene.cpp) has them.
    const auto block{glGetProgramResourceIndex(program, GL_UNIFORM_BLOCK, "PushConstants")};
    ASSERT_NE(block, GL_INVALID_INDEX);
    constexpr GLenum bindingProperty{GL_BUFFER_BINDING};
    GLint binding{-1};
    glGetProgramResourceiv(program, GL_UNIFORM_BLOCK, block, 1, &bindingProperty, 1, nullptr, &binding);
    EXPECT_EQ(binding, VE::Bindings::PushConstantsBinding);
    for (const auto& [interface, name, offset] : {EngineBlockMember{GL_UNIFORM, "Planes[0]", 0}, EngineBlockMember{GL_UNIFORM, "InstanceCount", 96}}) {
        const auto index{glGetProgramResourceIndex(program, interface, name)};
        ASSERT_NE(index, GL_INVALID_INDEX) << name;
        constexpr GLenum offsetProperty{GL_OFFSET};
        GLint value{-1};
        glGetProgramResourceiv(program, interface, index, 1, &offsetProperty, 1, nullptr, &value);
        EXPECT_EQ(value, offset) << name;
    }
}

namespace {

// The numbers of what a program reads from buffers and textures, with the names: its uniform blocks, its storage blocks and its
// samplers (the unit that each is bound to).
std::vector<std::pair<std::string, GLint>> ResourceNumbers(const GLuint program) {
    std::vector<std::pair<std::string, GLint>> numbers;
    for (const GLenum interface : {GL_UNIFORM_BLOCK, GL_SHADER_STORAGE_BLOCK}) {
        GLint count{};
        glGetProgramInterfaceiv(program, interface, GL_ACTIVE_RESOURCES, &count);
        for (GLint block{0}; block < count; ++block) {
            constexpr GLenum bindingProperty{GL_BUFFER_BINDING};
            GLint binding{-1};
            glGetProgramResourceiv(program, interface, static_cast<GLuint>(block), 1, &bindingProperty, 1, nullptr, &binding);
            std::array<char, 128> name{};
            glGetProgramResourceName(program, interface, static_cast<GLuint>(block), static_cast<GLsizei>(name.size()), nullptr, name.data());
            numbers.emplace_back(name.data(), binding);
        }
    }
    GLint uniformCount{};
    glGetProgramInterfaceiv(program, GL_UNIFORM, GL_ACTIVE_RESOURCES, &uniformCount);
    for (GLint uniform{0}; uniform < uniformCount; ++uniform) {
        constexpr std::array<GLenum, 3> properties{GL_TYPE, GL_LOCATION, GL_BLOCK_INDEX};
        std::array<GLint, 3> values{};
        glGetProgramResourceiv(program, GL_UNIFORM, static_cast<GLuint>(uniform), static_cast<GLsizei>(properties.size()), properties.data(),
                               static_cast<GLsizei>(values.size()), nullptr, values.data());
        const auto [type, location, block] = values;
        const auto isSampler{type == static_cast<GLint>(GL_SAMPLER_2D) || type == static_cast<GLint>(GL_SAMPLER_2D_SHADOW) ||
                             type == static_cast<GLint>(GL_SAMPLER_BUFFER)};
        // The members of a block are not samplers; the other uniforms of the default block are.
        if (block != -1 || !isSampler) {
            continue;
        }
        GLint unit{-1};
        glGetUniformiv(program, location, &unit);
        std::array<char, 128> name{};
        glGetProgramResourceName(program, GL_UNIFORM, static_cast<GLuint>(uniform), static_cast<GLsizei>(name.size()), nullptr, name.data());
        numbers.emplace_back(name.data(), unit);
    }
    return numbers;
}

// The files of a program of the engine.
struct ProgramFiles {
    const char* Vertex{};
    // Null for a compute shader, which is one file.
    const char* Fragment{};
};

class ProgramNumbers : public ShaderTest, public testing::WithParamInterface<ProgramFiles> {};

}

// Vulkan gives one number to each resource of a pipeline, where OpenGL numbers the uniform blocks, the storage blocks and the
// samplers each from 0: see "Phase 0.4" in Docs/Vulkan.md.
TEST_P(ProgramNumbers, EveryResourceHasItsOwnNumber) {
    const auto basePath{Paths::GetShadersDirectory().string() + "/"};
    const auto shader{GetParam().Fragment ? std::make_unique<Shader>(basePath + GetParam().Vertex, basePath + GetParam().Fragment)
                                          : std::make_unique<Shader>(basePath + GetParam().Vertex)};
    EXPECT_THAT(LogTesting::Messages(LogLevel::Error), IsEmpty());

    std::map<GLint, std::string> namesByNumber;
    for (const auto& [name, number] : ResourceNumbers(ProgramOf(*shader))) {
        const auto [place, isNew] = namesByNumber.emplace(number, name);
        EXPECT_TRUE(isNew) << name << " and " << place->second << " are both number " << number;
    }
    EXPECT_FALSE(namesByNumber.empty());
}

INSTANTIATE_TEST_SUITE_P(
        Engine, ProgramNumbers,
        testing::Values(ProgramFiles{"vertex.glsl", "fragment.glsl"}, ProgramFiles{"ShadowVertex.glsl", "EmptyFrag.glsl"},
                        ProgramFiles{"PickingVertex.glsl", "PickingFragment.glsl"}, ProgramFiles{"debug_vertex.glsl", "debug_fragment.glsl"},
                        ProgramFiles{"ParticleLinesVertex.glsl", "ParticleLinesFragment.glsl"},
                        ProgramFiles{"ScreenVertexShader.glsl", "ScreenFragmentShader.glsl"}, ProgramFiles{"ParticleConstraints.glsl"},
                        ProgramFiles{"ParticleAnchors.glsl"}, ProgramFiles{"ParticleCarry.glsl"}, ProgramFiles{"ParticleIntegrate.glsl"},
                        ProgramFiles{"ParticleVelocities.glsl"}, ProgramFiles{"ParticleGrid.glsl"}, ProgramFiles{"ParticleRegions.glsl"},
                        ProgramFiles{"ParticleContacts.glsl"}, ProgramFiles{"ParticleContactVelocities.glsl"},
                        ProgramFiles{"ClothVertices.glsl"}, ProgramFiles{"CullInstances.glsl"}),
        [](const auto& info) {
            std::string name{info.param.Vertex};
            name.erase(name.find('.'));
            return name;
        });

INSTANTIATE_TEST_SUITE_P(
        Engine, EngineShaders,
        // The offsets are the ones of CameraData (CameraBuffer.cpp), LightsData (ScenePassSystem.cpp) and MaterialData (GpuScene.cpp).
        testing::Values(EngineShader{"Standard", "vertex.glsl", "fragment.glsl", {{"ShadowMap", VE::Bindings::ShadowMapBinding},
                                      {"TextureDiffuse0", VE::Bindings::TextureDiffuseBinding},
                                      {"TextureSpecular0", VE::Bindings::TextureSpecularBinding}},
                                     {{GL_UNIFORM_BLOCK, "Camera", VE::Bindings::CameraBinding},
                                      {GL_UNIFORM_BLOCK, "Lights", VE::Bindings::LightsBinding},
                                      {GL_SHADER_STORAGE_BLOCK, "MaterialBuffer", VE::Bindings::SceneMaterialBinding}},
                                     {{GL_UNIFORM, "View", 64},
                                      {GL_UNIFORM, "LightSpaceMatrix", 0},
                                      {GL_UNIFORM, "DirLights[0].Direction", 64},
                                      {GL_UNIFORM, "DirLights[3].Specular", 64 + 3 * 64 + 48},
                                      {GL_UNIFORM, "PointLights[0].Position", 320},
                                      {GL_UNIFORM, "PointLights[0].Constant", 332},
                                      {GL_UNIFORM, "PointLights[15].Quadratic", 320 + 15 * 64 + 44},
                                      {GL_UNIFORM, "DirLightCount", 1344},
                                      {GL_UNIFORM, "PointLightCount", 1348},
                                      {GL_UNIFORM, "ShadowLightIndex", 1352},
                                      {GL_BUFFER_VARIABLE, "materials[0].SpecularColor", 16},
                                      {GL_BUFFER_VARIABLE, "materials[0].HasTextureSpecular", 32}}},
                        EngineShader{"Shadow", "ShadowVertex.glsl", "EmptyFrag.glsl", {}, {{GL_UNIFORM_BLOCK, "Camera", VE::Bindings::CameraBinding}}},
                        EngineShader{"Picking", "PickingVertex.glsl", "PickingFragment.glsl", {{"TextureDiffuse0", VE::Bindings::TextureDiffuseBinding}},
                                     {{GL_UNIFORM_BLOCK, "Camera", VE::Bindings::CameraBinding},
                                      {GL_SHADER_STORAGE_BLOCK, "MaterialBuffer", VE::Bindings::SceneMaterialBinding}},
                                     {{GL_BUFFER_VARIABLE, "materials[0].HasTextureDiffuse", 28}}},
                        // The offsets are the ones of DebugLineConstants (LineDrawer.cpp) and ParticleLineConstants (ParticleLineDrawer.cpp).
                        EngineShader{"Debug", "debug_vertex.glsl", "debug_fragment.glsl", {},
                                     {{GL_UNIFORM_BLOCK, "PushConstants", VE::Bindings::PushConstantsBinding}},
                                     {{GL_UNIFORM, "Projection", 0}, {GL_UNIFORM, "DebugColor", 64}}},
                        EngineShader{"ParticleLines", "ParticleLinesVertex.glsl", "ParticleLinesFragment.glsl", {},
                                     {{GL_UNIFORM_BLOCK, "PushConstants", VE::Bindings::PushConstantsBinding}},
                                     {{GL_UNIFORM, "ViewProjection", 0},
                                      {GL_UNIFORM, "Origin", 64},
                                      {GL_UNIFORM, "Alpha", 76},
                                      {GL_UNIFORM, "DebugColor", 80},
                                      {GL_UNIFORM, "AreCrosses", 92}}},
                        EngineShader{"Screen", "ScreenVertexShader.glsl", "ScreenFragmentShader.glsl", {{"screenTexture", VE::Bindings::ScreenTextureBinding}}}),
        [](const auto& info) { return std::string{info.param.Name}; });
