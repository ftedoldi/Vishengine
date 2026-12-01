#include "Support/GlmTesting.h"
#include "Support/LogTesting.h"
#include "Support/OpenGLTest.h"
#include "Support/TempDirectory.h"

#include "Controllers/ShadersController.h"
#include "Platform/Paths.h"
#include "Shaders/Shader.h"

#include <gmock/gmock.h>

#include <array>
#include <memory>
#include <stdexcept>
#include <string>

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

class ShaderTest : public OpenGLTest {
protected:
    void SetUp() override {
        OpenGLTest::SetUp();
        Log::Clear();
    }

    std::unique_ptr<Shader> MakeShader(const std::string& vertexSource, const std::string& fragmentSource) {
        return std::make_unique<Shader>(Directory.Write("vertex.glsl", vertexSource).string(),
                                        Directory.Write("fragment.glsl", fragmentSource).string());
    }

    static GLuint ProgramOf(const Shader& shader) {
        shader.UseProgram();
        GLint program{};
        glGetIntegerv(GL_CURRENT_PROGRAM, &program);
        return static_cast<GLuint>(program);
    }

    template<int Count>
    static std::array<float, Count> FloatUniform(const GLuint program, const char* const name) {
        std::array<float, Count> value{};
        glGetUniformfv(program, glGetUniformLocation(program, name), value.data());
        return value;
    }

    static int IntUniform(const GLuint program, const char* const name) {
        int value{};
        glGetUniformiv(program, glGetUniformLocation(program, name), &value);
        return value;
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
    const auto existing{Directory.Write("vertex.glsl", VertexSource).string()};
    const auto missing{(Directory.Path() / "missing.glsl").string()};
    EXPECT_THROW((Shader{missing, existing}), std::runtime_error);
    EXPECT_THROW((Shader{existing, missing}), std::runtime_error);
}

TEST_F(ShaderTest, CompilationErrorsAreLogged) {
    const auto shader{MakeShader("#version 460 core\nthis is not glsl", FragmentSource)};
    EXPECT_TRUE(LogTesting::HasMessage(LogLevel::Error, "Shader compilation failed"));
}

TEST_F(ShaderTest, LinkErrorsAreLogged) {
    const auto shader{MakeShader("#version 460 core\nout vec3 Value;\nvoid main() { Value = vec3(0); gl_Position = vec4(0); }",
                                 "#version 460 core\nin vec4 Value;\nout vec4 FragColor;\nvoid main() { FragColor = Value; }")};
    EXPECT_TRUE(LogTesting::HasMessage(LogLevel::Error, "Shader program linking failed"));
}

TEST_F(ShaderTest, EmptySourcesAreReported) {
    const auto shader{MakeShader("", "")};
    EXPECT_FALSE(LogTesting::Messages(LogLevel::Error).empty());
}

TEST_F(ShaderTest, ComputeShadersCanBeDispatched) {
    const Shader shader{Directory.Write("compute.glsl", R"(#version 460 core
layout (local_size_x = 1) in;
layout (std430, binding = 0) buffer Output { vec4 result; };
uniform uint Factor;
uniform vec4 Values[2];
void main() { result = (Values[0] + Values[1]) * float(Factor); }
)").string()};
    EXPECT_THAT(LogTesting::Messages(LogLevel::Error), IsEmpty());

    GLuint buffer{};
    glCreateBuffers(1, &buffer);
    glNamedBufferData(buffer, 16, nullptr, GL_DYNAMIC_DRAW);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, buffer);
    shader.UseProgram();
    shader.SetUniformUint("Factor", 3);
    shader.SetUniformVec4Array("Values", std::array{glm::vec4{1.f, 2.f, 3.f, 4.f}, glm::vec4{10.f, 20.f, 30.f, 40.f}});
    glDispatchCompute(1, 1, 1);
    glMemoryBarrier(GL_BUFFER_UPDATE_BARRIER_BIT);
    glm::vec4 result{};
    glGetNamedBufferSubData(buffer, 0, 16, &result);
    EXPECT_EQ(result, glm::vec4(33.f, 66.f, 99.f, 132.f));
    glDeleteBuffers(1, &buffer);
}

TEST_F(ShaderTest, ComputeShaderProblemsAreReported) {
    EXPECT_THROW(Shader{(Directory.Path() / "missing.glsl").string()}, std::runtime_error);
    const Shader shader{Directory.Write("compute.glsl", "#version 460 core\nthis is not glsl").string()};
    EXPECT_TRUE(LogTesting::HasMessage(LogLevel::Error, "Shader compilation failed"));
}

TEST_F(ShaderTest, SetsUniforms) {
    const auto shader{MakeShader(VertexSource, FragmentSource)};
    const auto program{ProgramOf(*shader)};

    const auto matrix{glm::translate(glm::mat4{1.f}, glm::vec3{1.f, 2.f, 3.f})};
    shader->SetUniformMat4("Matrix", matrix);
    glm::mat4 readMatrix{};
    glGetUniformfv(program, glGetUniformLocation(program, "Matrix"), &readMatrix[0][0]);
    EXPECT_MAT4_NEAR(readMatrix, matrix, 0.f);

    shader->SetUniformVec3("Vector3", 1.f, 2.f, 3.f);
    EXPECT_THAT(FloatUniform<3>(program, "Vector3"), testing::ElementsAre(1.f, 2.f, 3.f));
    shader->SetUniformVec3("Vector3", glm::vec3{4.f, 5.f, 6.f});
    EXPECT_THAT(FloatUniform<3>(program, "Vector3"), testing::ElementsAre(4.f, 5.f, 6.f));

    shader->SetUniformVec4("Vector4", 1.f, 2.f, 3.f, 4.f);
    EXPECT_THAT(FloatUniform<4>(program, "Vector4"), testing::ElementsAre(1.f, 2.f, 3.f, 4.f));
    shader->SetUniformVec4("Vector4", glm::vec4{5.f, 6.f, 7.f, 8.f});
    EXPECT_THAT(FloatUniform<4>(program, "Vector4"), testing::ElementsAre(5.f, 6.f, 7.f, 8.f));

    shader->SetUniformFloat("Float", 0.5f);
    EXPECT_THAT(FloatUniform<1>(program, "Float"), testing::ElementsAre(0.5f));

    shader->SetUniformInt("Int", 7);
    EXPECT_EQ(IntUniform(program, "Int"), 7);

    shader->SetBool("Bool", true);
    EXPECT_EQ(IntUniform(program, "Bool"), 1);
    shader->SetBool("Bool", false);
    EXPECT_EQ(IntUniform(program, "Bool"), 0);
}

TEST_F(ShaderTest, QuaternionsAreSentAsXyzw) {
    const auto shader{MakeShader(VertexSource, FragmentSource)};
    const auto program{ProgramOf(*shader)};
    glm::quat quaternion{};
    quaternion.x = 1.f;
    quaternion.y = 2.f;
    quaternion.z = 3.f;
    quaternion.w = 4.f;
    shader->SetUniformQuat("Quaternion", quaternion);
    EXPECT_THAT(FloatUniform<4>(program, "Quaternion"), testing::ElementsAre(1.f, 2.f, 3.f, 4.f));
}

TEST_F(ShaderTest, UnknownUniformsAreIgnored) {
    const auto shader{MakeShader(VertexSource, FragmentSource)};
    shader->UseProgram();
    shader->SetUniformFloat("DoesNotExist", 1.f);
    shader->SetUniformFloat("DoesNotExist", 2.f);
    EXPECT_EQ(glGetError(), static_cast<GLenum>(GL_NO_ERROR));
}

TEST_F(ShaderTest, ReleasesTheProgram) {
    auto shader{MakeShader(VertexSource, FragmentSource)};
    const auto program{ProgramOf(*shader)};
    EXPECT_EQ(glIsProgram(program), GL_TRUE);
    glUseProgram(0);
    shader.reset();
    EXPECT_EQ(glIsProgram(program), GL_FALSE);
}

TEST_F(ShaderTest, ControllerReturnsTheShaderOfEachId) {
    ShadersController controller{};
    auto standard{MakeShader(VertexSource, FragmentSource)};
    auto shadow{MakeShader(VertexSource, FragmentSource)};
    const auto* const standardPointer{standard.get()};
    const auto* const shadowPointer{shadow.get()};
    controller.AddShader(ShaderID::Standard, std::move(standard));
    controller.AddShader(ShaderID::Shadow, std::move(shadow));
    EXPECT_EQ(controller.GetShader(ShaderID::Standard), standardPointer);
    EXPECT_EQ(controller.GetShader(ShaderID::Shadow), shadowPointer);
}

// ---------------------------------------------------------------------------------------------------------------------
// The shaders of the engine
// ---------------------------------------------------------------------------------------------------------------------

struct EngineShader {
    const char* Name{};
    const char* Vertex{};
    const char* Fragment{};
    // Uniforms set by the engine: a typo in a name would be silently ignored at run time.
    std::vector<const char*> Uniforms{};
};

class EngineShaders : public ShaderTest, public testing::WithParamInterface<EngineShader> {};

TEST_P(EngineShaders, CompileAndDeclareTheUniformsUsedByTheEngine) {
    const auto basePath{Paths::GetShadersDirectory().string() + "/"};
    const Shader shader{basePath + GetParam().Vertex, basePath + GetParam().Fragment};
    EXPECT_THAT(LogTesting::Messages(LogLevel::Error), IsEmpty());

    const auto program{ProgramOf(shader)};
    for (const auto* const uniform : GetParam().Uniforms) {
        EXPECT_NE(glGetUniformLocation(program, uniform), -1) << uniform;
    }
}

TEST_F(ShaderTest, TheCullingShaderCompiles) {
    const Shader shader{Paths::GetShadersDirectory().string() + "/CullInstances.glsl"};
    EXPECT_THAT(LogTesting::Messages(LogLevel::Error), IsEmpty());
    const auto program{ProgramOf(shader)};
    EXPECT_NE(glGetUniformLocation(program, "Planes"), -1);
    EXPECT_NE(glGetUniformLocation(program, "InstanceCount"), -1);
}

INSTANTIATE_TEST_SUITE_P(
        Engine, EngineShaders,
        testing::Values(EngineShader{"Standard", "vertex.glsl", "fragment.glsl",
                                     {"Projection", "View", "LightSpaceMatrix", "NumDirLights", "NumPointLights", "ShadowMap", "ShadowLightIndex",
                                      "HasTextureDiffuse", "HasTextureSpecular", "TextureDiffuse0", "TextureSpecular0", "DiffuseColor", "SpecularColor",
                                      "dirLights[0].Direction", "dirLights[3].Ambient", "dirLights[0].Diffuse", "dirLights[0].Specular",
                                      "pointLights[0].Position", "pointLights[15].Ambient", "pointLights[0].Diffuse", "pointLights[0].Specular",
                                      "pointLights[0].Constant", "pointLights[0].Linear", "pointLights[0].Quadratic"}},
                        EngineShader{"Shadow", "ShadowVertex.glsl", "EmptyFrag.glsl", {"Projection", "View"}},
                        EngineShader{"Debug", "debug_vertex.glsl", "debug_fragment.glsl", {"Projection", "DebugColor"}},
                        EngineShader{"Screen", "ScreenVertexShader.glsl", "ScreenFragmentShader.glsl", {"screenTexture"}}),
        [](const auto& info) { return std::string{info.param.Name}; });
