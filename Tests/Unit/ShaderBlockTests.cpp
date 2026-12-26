// Where the members of the blocks of the shaders are, read from the SPIR-V that the build makes. The C++ structs that fill the blocks have
// the same offsets, which they check with a static_assert of their own: a block that changes in a shader and not in C++ fails here.

#include "Platform/Paths.h"

#include <gtest/gtest.h>

#include <cctype>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

// The numbers of SPIR-V that say the names and the offsets (the specification, "Instructions" and "Decoration").
constexpr uint32_t OpName{5};
constexpr uint32_t OpMemberName{6};
constexpr uint32_t OpMemberDecorate{72};
constexpr uint32_t DecorationOffset{35};
constexpr std::size_t HeaderWords{5};

// What a SPIR-V file says of the structs of a shader, each known by the number that the file gives it.
struct ShaderStructs {
    std::map<uint32_t, std::string> Names{};
    std::map<std::pair<uint32_t, uint32_t>, std::string> MemberNames{};
    std::map<std::pair<uint32_t, uint32_t>, uint32_t> MemberOffsets{};

    // The offset of a member of a struct, by their names. None when the shader has no such member.
    [[nodiscard]] std::optional<uint32_t> OffsetOf(const std::string_view structName, const std::string_view member) const {
        for (const auto& [place, name] : MemberNames) {
            const auto structFound{Names.find(place.first)};
            const auto offset{MemberOffsets.find(place)};
            if (name == member && structFound != Names.end() && structFound->second == structName && offset != MemberOffsets.end()) {
                return offset->second;
            }
        }
        return std::nullopt;
    }
};

std::vector<uint32_t> ReadWords(const std::filesystem::path& path) {
    std::ifstream stream{path, std::ios::binary | std::ios::ate};
    if (!stream) {
        return {};
    }
    std::vector<uint32_t> words(static_cast<std::size_t>(stream.tellg()) / sizeof(uint32_t));
    stream.seekg(0);
    stream.read(reinterpret_cast<char*>(words.data()), static_cast<std::streamsize>(words.size() * sizeof(uint32_t)));
    return words;
}

// A text of SPIR-V: its bytes one after the other in the words, up to a zero.
std::string ReadText(const std::span<const uint32_t> words) {
    const std::string_view bytes{reinterpret_cast<const char*>(words.data()), words.size_bytes()};
    return std::string{bytes.substr(0, bytes.find('\0'))};
}

ShaderStructs ReadStructs(const std::string& shader) {
    const auto words{ReadWords(Paths::GetSpirvDirectory() / (shader + ".spv"))};
    ShaderStructs structs{};
    // After the header, each instruction starts with a word that holds its length in words and what it is.
    for (auto at{HeaderWords}; at < words.size();) {
        const auto length{static_cast<std::size_t>(words[at] >> 16)};
        if (length == 0 || at + length > words.size()) {
            break;
        }
        const std::span instruction{words.data() + at, length};
        switch (words[at] & 0xFFFFu) {
            case OpName:
                structs.Names[instruction[1]] = ReadText(instruction.subspan(2));
                break;
            case OpMemberName:
                structs.MemberNames[{instruction[1], instruction[2]}] = ReadText(instruction.subspan(3));
                break;
            case OpMemberDecorate:
                if (instruction[3] == DecorationOffset) {
                    structs.MemberOffsets[{instruction[1], instruction[2]}] = instruction[4];
                }
                break;
            default:
                break;
        }
        at += length;
    }
    return structs;
}

struct BlockMember {
    const char* Shader{};
    const char* Struct{};
    const char* Member{};
    uint32_t Offset{};
};

class ShaderBlocks : public testing::TestWithParam<BlockMember> {};

}

TEST_P(ShaderBlocks, AMemberIsWhereTheStructOfTheEngineHasIt) {
    const auto& [shader, structName, member, offset]{GetParam()};
    const auto found{ReadStructs(shader).OffsetOf(structName, member)};
    ASSERT_TRUE(found.has_value()) << shader << ".spv has no " << structName << "." << member;
    EXPECT_EQ(*found, offset);
}

INSTANTIATE_TEST_SUITE_P(
    Engine, ShaderBlocks,
    testing::Values(
        // CameraData (CameraBuffer.cpp).
        BlockMember{"SceneVertex", "Camera", "Projection", 0}, BlockMember{"SceneVertex", "Camera", "View", 64},
        // LightsData and its lights (SceneLights.h).
        BlockMember{"SceneFragment", "Lights", "ShadowMatrices", 0}, BlockMember{"SceneFragment", "Lights", "DirLights", 256},
        BlockMember{"SceneFragment", "Lights", "PointLights", 448}, BlockMember{"SceneFragment", "Lights", "ShadowTexelSizes", 1728},
        BlockMember{"SceneFragment", "Lights", "DirLightCount", 1744}, BlockMember{"SceneFragment", "Lights", "PointLightCount", 1748},
        BlockMember{"SceneFragment", "Lights", "ShadowLightIndex", 1752},
        BlockMember{"SceneFragment", "DirectionalLight", "Direction", 0}, BlockMember{"SceneFragment", "DirectionalLight", "Diffuse", 16},
        BlockMember{"SceneFragment", "DirectionalLight", "Specular", 32},
        BlockMember{"SceneFragment", "PointLight", "Position", 0}, BlockMember{"SceneFragment", "PointLight", "Constant", 12},
        BlockMember{"SceneFragment", "PointLight", "Diffuse", 16}, BlockMember{"SceneFragment", "PointLight", "Linear", 28},
        BlockMember{"SceneFragment", "PointLight", "Specular", 32}, BlockMember{"SceneFragment", "PointLight", "Quadratic", 44},
        BlockMember{"SceneFragment", "PointLight", "Direction", 48}, BlockMember{"SceneFragment", "PointLight", "ConeCosine", 60},
        BlockMember{"SceneFragment", "PointLight", "ConeSharpness", 64},
        // FogData (FogBuffer.cpp).
        BlockMember{"SceneFragment", "Fog", "FogDensity", 0}, BlockMember{"SceneFragment", "Fog", "FogHeight", 4}, BlockMember{"SceneFragment", "Fog", "FogHeightFalloff", 8},
        // SkyData (SkyData.h).
        BlockMember{"SkyFragment", "PushConstants", "SkyColor", 0}, BlockMember{"SkyFragment", "PushConstants", "SkyKind", 12},
        BlockMember{"SkyFragment", "PushConstants", "SunIrradiance", 16}, BlockMember{"SkyFragment", "PushConstants", "Haze", 28},
        BlockMember{"SkyFragment", "PushConstants", "ToSun", 32}, BlockMember{"SkyFragment", "PushConstants", "GroundAlbedo", 48},
        // MaterialData, InstanceData, DrawableInfo, DrawCommand and CullConstants (GpuScene.cpp).
        BlockMember{"SceneFragment", "Material", "DiffuseColor", 0}, BlockMember{"SceneFragment", "Material", "SpecularColor", 16},
        BlockMember{"SceneFragment", "Material", "HasTextureDiffuse", 28}, BlockMember{"SceneFragment", "Material", "HasTextureSpecular", 32},
        BlockMember{"CullInstances", "InstanceData", "WorldPosition", 0}, BlockMember{"CullInstances", "InstanceData", "WorldRotation", 16},
        BlockMember{"CullInstances", "InstanceData", "DrawableID", 12}, BlockMember{"CullInstances", "InstanceData", "WorldScale", 32}, BlockMember{"CullInstances", "DrawableInfo", "CommandIndex", 0},
        BlockMember{"CullInstances", "DrawableInfo", "BaseInstance", 4}, BlockMember{"CullInstances", "DrawableInfo", "MaterialIndex", 8},
        BlockMember{"CullInstances", "DrawableInfo", "MeshIndex", 12},
        // BoundsData (MeshStore.h).
        BlockMember{"CullInstances", "MeshBounds", "Min", 0}, BlockMember{"CullInstances", "MeshBounds", "Max", 16},
        BlockMember{"StoreBounds", "MeshBounds", "Min", 0}, BlockMember{"StoreBounds", "MeshBounds", "Max", 16},
        BlockMember{"CullInstances", "DrawCommand", "IndexCount", 0}, BlockMember{"CullInstances", "DrawCommand", "InstanceCount", 4},
        BlockMember{"CullInstances", "DrawCommand", "FirstIndex", 8}, BlockMember{"CullInstances", "DrawCommand", "BaseVertex", 12},
        BlockMember{"CullInstances", "DrawCommand", "BaseInstance", 16}, BlockMember{"CullInstances", "PushConstants", "Planes", 0},
        BlockMember{"CullInstances", "PushConstants", "InstanceCount", 96}, BlockMember{"CullInstances", "PushConstants", "LayerBit", 100}, BlockMember{"CullInstances", "PushConstants", "Phase", 104},
        BlockMember{"ReduceDepth", "PushConstants", "LevelSize", 8}, BlockMember{"ReduceDepth", "PushConstants", "SourceLevel", 16},
        BlockMember{"CullInstances", "InstanceData", "HiddenLayers", 44},
        // MaterialData (SceneData.h).
        BlockMember{"SceneBlendedFragment", "Material", "DiffuseColor", 0}, BlockMember{"SceneBlendedFragment", "Material", "SpecularColor", 16},
        BlockMember{"SceneBlendedFragment", "Material", "HasTextureDiffuse", 28}, BlockMember{"SceneBlendedFragment", "Material", "HasTextureSpecular", 32},
        BlockMember{"SceneBlendedFragment", "Material", "Opacity", 36}, BlockMember{"SceneBlendedFragment", "Material", "IsMasked", 40},
        // InstancingConstants (SceneInstancedMeshes.cpp).
        BlockMember{"WriteInstances", "PushConstants", "Origin", 0}, BlockMember{"WriteInstances", "PushConstants", "Alpha", 12},
        BlockMember{"WriteInstances", "PushConstants", "Scale", 16}, BlockMember{"WriteInstances", "PushConstants", "FirstPosition", 20},
        BlockMember{"WriteInstances", "PushConstants", "FirstInstance", 24}, BlockMember{"WriteInstances", "PushConstants", "Count", 28},
        BlockMember{"WriteInstances", "PushConstants", "DrawableID", 32}, BlockMember{"WriteInstances", "PushConstants", "HiddenLayers", 36},
        BlockMember{"WriteInstances", "InstanceData", "HiddenLayers", 44},
        // GpuStepUniforms, the moves of GpuFixedMoves, and TeleportConstants (GpuParticleSolver.cpp).
        BlockMember{"ParticleFixedMoves", "Step", "Gravity", 0}, BlockMember{"ParticleFixedMoves", "Step", "SubstepSeconds", 12},
        BlockMember{"ParticleFixedMoves", "Step", "ParticleCount", 16}, BlockMember{"ParticleFixedMoves", "Step", "MoveCount", 20},
        BlockMember{"ParticleFixedMoves", "Step", "PlaneCount", 24}, BlockMember{"ParticleFixedMoves", "Step", "SolidCount", 28},
        BlockMember{"ParticleFixedMoves", "Step", "InverseSubstepSquared", 32}, BlockMember{"ParticleFixedMoves", "Step", "MaxDepenetrationMotion", 36},
        BlockMember{"ParticleFixedMoves", "Step", "RestitutionThreshold", 40}, BlockMember{"ParticleFixedMoves", "Step", "Restitution", 44},
        BlockMember{"ParticleFixedMoves", "Step", "Friction", 48}, BlockMember{"ParticleFixedMoves", "Step", "MaxPairDepenetrationMotion", 52},
        BlockMember{"ParticleFixedMoves", "Step", "InverseCellSize", 56}, BlockMember{"ParticleFixedMoves", "Step", "SlotMask", 60},
        BlockMember{"ParticleFixedMoves", "Step", "LargestRadius", 64}, BlockMember{"ParticleFixedMoves", "Step", "InverseRegionSize", 68},
        BlockMember{"ParticleFixedMoves", "Step", "StepSeconds", 72}, BlockMember{"ParticleFixedMoves", "Step", "StepSlack", 76},
        BlockMember{"ParticleFixedMoves", "FixedMove", "Start", 0}, BlockMember{"ParticleFixedMoves", "FixedMove", "Particle", 12},
        BlockMember{"ParticleFixedMoves", "FixedMove", "Target", 16}, BlockMember{"ParticleTeleport", "PushConstants", "Pivot", 0},
        BlockMember{"ParticleTeleport", "PushConstants", "FirstParticle", 12}, BlockMember{"ParticleTeleport", "PushConstants", "Translation", 16},
        BlockMember{"ParticleTeleport", "PushConstants", "ParticleCount", 28}, BlockMember{"ParticleTeleport", "PushConstants", "Rotation", 32},
        // DistanceConstraint and SolveConstants (GpuConstraints.cpp).
        BlockMember{"ParticleConstraints", "DistanceConstraint", "First", 0}, BlockMember{"ParticleConstraints", "DistanceConstraint", "Second", 4},
        BlockMember{"ParticleConstraints", "DistanceConstraint", "RestLength", 8},
        BlockMember{"ParticleConstraints", "DistanceConstraint", "Compliance", 12},
        BlockMember{"ParticleConstraints", "PushConstants", "FirstConstraint", 0},
        BlockMember{"ParticleConstraints", "PushConstants", "ConstraintCount", 4},
        // WrittenObject and its constants (ParticleVertexWriter.cpp).
        BlockMember{"RopeVertices", "WrittenObject", "ParticleToEntity", 0}, BlockMember{"RopeVertices", "WrittenObject", "FirstParticle", 64},
        BlockMember{"RopeVertices", "WrittenObject", "ParticleCount", 68}, BlockMember{"RopeVertices", "WrittenObject", "Columns", 72},
        BlockMember{"RopeVertices", "WrittenObject", "BaseVertex", 76}, BlockMember{"RopeVertices", "WrittenObject", "Scale", 80},
        BlockMember{"RopeVertices", "WrittenObject", "Radius", 92}, BlockMember{"RopeVertices", "WrittenObject", "MeshIndex", 96},
        BlockMember{"StoreBounds", "WrittenObject", "MeshIndex", 96}, BlockMember{"StoreBounds", "PushConstants", "ObjectCount", 0},
        BlockMember{"RopeVertices", "PushConstants", "Alpha", 0}, BlockMember{"RopeVertices", "PushConstants", "FirstObject", 4},
        // LineConstants (LineDrawer.cpp) and ParticleLineConstants (ParticleLineDrawer.cpp).
        BlockMember{"LineVertex", "PushConstants", "Projection", 0}, BlockMember{"LineVertex", "PushConstants", "Color", 64},
        BlockMember{"ParticleLinesVertex", "PushConstants", "ViewProjection", 0}, BlockMember{"ParticleLinesVertex", "PushConstants", "Origin", 64},
        BlockMember{"ParticleLinesVertex", "PushConstants", "Alpha", 76}, BlockMember{"ParticleLinesVertex", "PushConstants", "Color", 80},
        BlockMember{"ParticleLinesVertex", "PushConstants", "AreCrosses", 92},
        // MaskConstants, BlurConstants and OverlayConstants (CullingOverlay.cpp).
        BlockMember{"CullingMaskFragment", "PushConstants", "Color", 0}, BlockMember{"GaussianBlurFragment", "PushConstants", "Step", 0},
        BlockMember{"CullingOverlayFragment", "PushConstants", "FillOpacity", 0}, BlockMember{"CullingOverlayFragment", "PushConstants", "HaloOpacity", 4},
        // ToneMappingConstants (ToneMappingSystem.cpp).
        BlockMember{"ToneMappingFragment", "PushConstants", "Exposure", 0}, BlockMember{"ToneMappingFragment", "PushConstants", "RollsOff", 4}),
    [](const auto& info) {
        // A name of a test has letters and digits only.
        std::string name{std::string{info.param.Shader} + "X" + info.param.Struct + "X" + info.param.Member};
        std::erase_if(name, [](const char letter) { return std::isalnum(static_cast<unsigned char>(letter)) == 0; });
        return name;
    });
