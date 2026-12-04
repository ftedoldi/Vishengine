#pragma once

#include <glm/glm.hpp>

#include <cstdint>
#include <cstring>
#include <string>
#include <string_view>
#include <vector>

// Generates small images and glTF models.
namespace TestAssets {

using Color = glm::u8vec4;

#pragma region Bytes

void AppendBytes(std::string& out, const void* data, std::size_t size);

template<typename T>
void Append(std::string& out, const T value) {
    AppendBytes(out, &value, sizeof(value));
}

#pragma endregion

#pragma region Images

// A 24 or 32 bits BMP. The pixels are given from the top-left corner, row by row.
std::string MakeBmp(int width, int height, const std::vector<Color>& pixels, bool hasAlpha);

// A grayscale PGM.
std::string MakeGrayscale(int width, int height, const std::vector<uint8_t>& pixels);

#pragma endregion

std::string Base64(std::string_view data);

// A glTF model whose meshes are made of 2 x 2 quads on the XY plane, facing +Z.
struct GltfQuads {
    // JSON of the nodes array, e.g. R"({"name": "Node", "mesh": 0})".
    std::string Nodes{};

    // JSON of the list of root nodes, e.g. "0, 1".
    std::string RootNodes{"0"};

    // For every mesh, the material of each of its quads.
    std::vector<std::vector<int>> Meshes{{0}};

    // JSON of the materials array.
    std::string Materials{R"({"pbrMetallicRoughness": {"baseColorFactor": [1, 1, 1, 1]}})"};

    // The URI of the only image (texture 0), if any.
    std::string ImageUri{};

    [[nodiscard]] std::string ToJson() const;
};

}
