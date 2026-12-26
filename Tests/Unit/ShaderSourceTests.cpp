// The numbers of what the shaders read from buffers and images, which Bindings.h gives them. Every pipeline of the engine has the same layout,
// which gives a number to a kind of resource (see Docs/Rendering.md): a shader must not use a number twice, nor give a resource
// a number that is of another kind. The shaders are read as text: they are compiled when the engine is built, and run by the GPU tests.

#include "Platform/Gpu/GpuBindings.h"
#include "Platform/Paths.h"

#include <gmock/gmock.h>

#include <algorithm>
#include <filesystem>
#include <format>
#include <fstream>
#include <iterator>
#include <map>
#include <regex>
#include <set>
#include <sstream>
#include <string>
#include <vector>

using testing::IsEmpty;

namespace {

// The numbers that the shaders find, which are the ones that Bindings.h makes constants of.
using Numbers = std::map<std::string, int>;

std::string NameOf(const GpuBindingKind kind) {
    switch (kind) {
        case GpuBindingKind::StorageBuffer: return "storage buffer";
        case GpuBindingKind::UniformBuffer: return "uniform block";
        case GpuBindingKind::Sampler:       return "sampler";
        case GpuBindingKind::CubeSampler:   return "sampler of a cube map";
        case GpuBindingKind::DepthSampler:  return "sampler of depths";
        case GpuBindingKind::StorageImage:  return "storage image";
    }
    return {};
}

std::string ReadFile(const std::filesystem::path& path) {
    std::ifstream file{path, std::ios::binary};
    return {std::istreambuf_iterator<char>{file}, {}};
}

// The constants of Bindings.h: "const int Name = 4;" or "const int Alias = Name;".
Numbers ReadBindings() {
    const auto text{ReadFile(Paths::GetShadersDirectory() / "Common" / "Bindings.h")};
    std::map<std::string, std::string> definitions{};
    const std::regex constant{R"(const int (\w+) = (\w+);)"};
    for (std::sregex_iterator it{text.begin(), text.end(), constant}; it != std::sregex_iterator{}; ++it) {
        definitions[(*it)[1].str()] = (*it)[2].str();
    }
    Numbers numbers{};
    for (const auto& [name, value] : definitions) {
        auto resolved{value};
        // An alias names another constant, which may be an alias.
        while (definitions.contains(resolved)) {
            resolved = definitions.at(resolved);
        }
        numbers[name] = std::stoi(resolved);
    }
    return numbers;
}

// The text of a shader with the files that it includes in the place of the lines that name them, each of them once. Bindings.h is the one
// that is not: it is what gives the numbers.
void ReadShader(const std::filesystem::path& path, std::set<std::filesystem::path>& read, std::string& text) {
    if (path.filename() == "Bindings.h" || !read.insert(path).second) {
        return;
    }
    std::istringstream lines{ReadFile(path)};
    const std::regex include{R"re(^\s*#include "([^"]+)")re"};
    for (std::string line; std::getline(lines, line);) {
        if (std::smatch match; std::regex_search(line, match, include)) {
            ReadShader((path.parent_path() / match[1].str()).lexically_normal(), read, text);
        } else {
            text += line + '\n';
        }
    }
}

struct Resource {
    std::string Name{};
    GpuBindingKind Kind{};
    int Number{};
};

// What a uniform with a type is, or a uniform block with that name.
GpuBindingKind KindOfUniform(const std::string& type) {
    if (type.starts_with("image")) {
        return GpuBindingKind::StorageImage;
    }
    if (type == "samplerCube") {
        return GpuBindingKind::CubeSampler;
    }
    if (type.starts_with("sampler")) {
        return type.ends_with("Shadow") ? GpuBindingKind::DepthSampler : GpuBindingKind::Sampler;
    }
    return GpuBindingKind::UniformBuffer;
}

// The resources that the text of a shader declares with a number: layout (..., binding = N) buffer Name { or uniform Name { or uniform sampler2D name;
std::vector<Resource> ResourcesOf(const std::string& text, const Numbers& numbers, std::vector<std::string>& problems) {
    std::vector<Resource> resources{};
    const std::regex declaration{R"(layout\s*\(([^)]*)\)\s*(?:(?:readonly|writeonly|restrict|coherent|volatile)\s+)*(buffer|uniform)\s+(?:(?:readonly|writeonly|restrict|coherent|volatile)\s+)*(\w+)(?:\s+(\w+))?)"};
    const std::regex binding{R"(binding\s*=\s*(\w+))"};
    for (std::sregex_iterator it{text.begin(), text.end(), declaration}; it != std::sregex_iterator{}; ++it) {
        const auto& match{*it};
        std::smatch bound{};
        const auto layout{match[1].str()};
        // A push constant block has no number.
        if (!std::regex_search(layout, bound, binding)) {
            continue;
        }
        const auto number{bound[1].str()};
        const auto type{match[3].str()};
        const auto kind{match[2].str() == "buffer" ? GpuBindingKind::StorageBuffer : KindOfUniform(type)};
        // The name of a block, or of an image after its type.
        const auto name{kind == GpuBindingKind::StorageBuffer || kind == GpuBindingKind::UniformBuffer ? type : match[4].str()};
        if (const auto found{numbers.find(number)}; found != numbers.end()) {
            resources.push_back({name, kind, found->second});
        } else if (!number.empty() && std::isdigit(static_cast<unsigned char>(number.front()))) {
            problems.push_back(std::format("{} has the number {} written in the shader: it is a constant of Bindings.h", name, number));
        } else {
            problems.push_back(std::format("{} has the number {}, which Bindings.h does not define", name, number));
        }
    }
    return resources;
}

// The files of the shaders that are one of the stages of a pipeline, with their folders: the ones that have a version, where the included ones
// have none.
std::vector<std::string> EntryShaders() {
    std::vector<std::string> names{};
    for (const auto& entry : std::filesystem::recursive_directory_iterator{Paths::GetShadersDirectory()}) {
        if (entry.path().extension() == ".glsl" && ReadFile(entry.path()).contains("#version")) {
            names.push_back(std::filesystem::relative(entry.path(), Paths::GetShadersDirectory()).generic_string());
        }
    }
    std::ranges::sort(names);
    return names;
}

class ShaderResources : public testing::TestWithParam<std::string> {
protected:
    void SetUp() override {
        std::set<std::filesystem::path> read{};
        std::string text{};
        ReadShader((Paths::GetShadersDirectory() / GetParam()).lexically_normal(), read, text);
        Resources = ResourcesOf(text, ReadBindings(), Problems);
    }

    std::vector<Resource> Resources{};

    std::vector<std::string> Problems{};
};

}

TEST(ShaderSources, BindingsHaveTheNumbersOfTheirKind) {
    const auto numbers{ReadBindings()};
    EXPECT_EQ(numbers.at("ParticlePositionBinding"), 0);
    EXPECT_EQ(numbers.at("StepBinding"), 10);
    EXPECT_EQ(numbers.at("TextureDiffuseBinding"), 14);
    // An alias is the number it names.
    EXPECT_EQ(numbers.at("ParticleMovedBinding"), numbers.at("ParticleConstraintBinding"));
    // What C++ reads is what the shaders read.
    EXPECT_EQ(numbers.at("BindingCount"), VE::Bindings::BindingCount);
}

TEST(ShaderSources, TheKindsOfTheNumbersFollowOneAnother) {
    using VE::Bindings::KindOf;
    EXPECT_EQ(KindOf(0), GpuBindingKind::StorageBuffer);
    EXPECT_EQ(KindOf(VE::Bindings::FirstUniformBinding - 1), GpuBindingKind::StorageBuffer);
    EXPECT_EQ(KindOf(VE::Bindings::FirstUniformBinding), GpuBindingKind::UniformBuffer);
    EXPECT_EQ(KindOf(VE::Bindings::FirstSamplerBinding), GpuBindingKind::Sampler);
    EXPECT_EQ(KindOf(VE::Bindings::FirstCubeSamplerBinding - 1), GpuBindingKind::Sampler);
    EXPECT_EQ(KindOf(VE::Bindings::FirstCubeSamplerBinding), GpuBindingKind::CubeSampler);
    EXPECT_EQ(KindOf(VE::Bindings::FirstDepthSamplerBinding - 1), GpuBindingKind::CubeSampler);
    EXPECT_EQ(KindOf(VE::Bindings::FirstDepthSamplerBinding), GpuBindingKind::DepthSampler);
    EXPECT_EQ(KindOf(VE::Bindings::FirstStorageImageBinding - 1), GpuBindingKind::DepthSampler);
    EXPECT_EQ(KindOf(VE::Bindings::FirstStorageImageBinding), GpuBindingKind::StorageImage);
    EXPECT_EQ(KindOf(VE::Bindings::BindingCount - 1), GpuBindingKind::StorageImage);
    EXPECT_LT(VE::Bindings::FirstUniformBinding, VE::Bindings::FirstSamplerBinding);
    EXPECT_LT(VE::Bindings::FirstSamplerBinding, VE::Bindings::FirstCubeSamplerBinding);
    EXPECT_LT(VE::Bindings::FirstCubeSamplerBinding, VE::Bindings::FirstDepthSamplerBinding);
    EXPECT_LT(VE::Bindings::FirstDepthSamplerBinding, VE::Bindings::FirstStorageImageBinding);
    EXPECT_LT(VE::Bindings::FirstStorageImageBinding, VE::Bindings::BindingCount);
}

TEST(ShaderSources, EveryStageOfThePipelinesIsFound) {
    const auto names{EntryShaders()};
    EXPECT_GE(names.size(), 20u);
    EXPECT_TRUE(std::ranges::contains(names, std::string{"Scene/SceneVertex.glsl"}));
    EXPECT_TRUE(std::ranges::contains(names, std::string{"Scene/CullInstances.glsl"}));
    EXPECT_FALSE(std::ranges::contains(names, std::string{"Common/Camera.glsl"})) << "included, not a stage";
}

TEST_P(ShaderResources, EveryNumberIsAConstantOfBindings) {
    EXPECT_THAT(Problems, IsEmpty());
}

TEST_P(ShaderResources, EveryResourceHasItsOwnNumber) {
    std::map<int, std::string> namesByNumber{};
    for (const auto& [name, kind, number] : Resources) {
        const auto [place, isNew] = namesByNumber.emplace(number, name);
        EXPECT_TRUE(isNew) << name << " and " << place->second << " are both number " << number;
    }
}

TEST_P(ShaderResources, EveryResourceHasANumberOfItsKind) {
    for (const auto& [name, kind, number] : Resources) {
        ASSERT_TRUE(number >= 0 && number < VE::Bindings::BindingCount) << name << " is number " << number << ", which the layout does not have";
        const auto kindOfNumber{VE::Bindings::KindOf(static_cast<uint32_t>(number))};
        EXPECT_EQ(kindOfNumber, kind) << name << " is a " << NameOf(kind) << " with number " << number << ", which is of a " << NameOf(kindOfNumber);
    }
}

INSTANTIATE_TEST_SUITE_P(Engine, ShaderResources, testing::ValuesIn(EntryShaders()), [](const auto& info) {
    // The name of the file alone: a name of a test has letters and digits only.
    return std::filesystem::path{info.param}.stem().string();
});
