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

inline void AppendBytes(std::string& out, const void* const data, const std::size_t size) {
    out.append(static_cast<const char*>(data), size);
}

template<typename T>
void Append(std::string& out, const T value) {
    AppendBytes(out, &value, sizeof(value));
}

// A 24 or 32 bits BMP. The pixels are given from the top-left corner, row by row.
inline std::string MakeBmp(const int width, const int height, const std::vector<Color>& pixels, const bool hasAlpha) {
    const int bytesPerPixel{hasAlpha ? 4 : 3};
    const int rowSize{(width * bytesPerPixel + 3) / 4 * 4};
    constexpr int headerSize{54};

    std::string bmp{"BM"};
    Append<uint32_t>(bmp, static_cast<uint32_t>(headerSize + rowSize * height));
    Append<uint32_t>(bmp, 0);
    Append<uint32_t>(bmp, headerSize);
    Append<uint32_t>(bmp, 40);
    Append<int32_t>(bmp, width);
    Append<int32_t>(bmp, height);
    Append<uint16_t>(bmp, 1);
    Append<uint16_t>(bmp, static_cast<uint16_t>(bytesPerPixel * 8));
    for (int i{0}; i < 6; ++i) {
        Append<uint32_t>(bmp, 0);
    }
    // Bottom-up rows.
    for (int y{height - 1}; y >= 0; --y) {
        std::string row{};
        for (int x{0}; x < width; ++x) {
            const auto& color{pixels.at(static_cast<std::size_t>(y * width + x))};
            row.push_back(static_cast<char>(color.b));
            row.push_back(static_cast<char>(color.g));
            row.push_back(static_cast<char>(color.r));
            if (hasAlpha) {
                row.push_back(static_cast<char>(color.a));
            }
        }
        row.resize(static_cast<std::size_t>(rowSize), '\0');
        bmp += row;
    }
    return bmp;
}

// A grayscale PGM.
inline std::string MakeGrayscale(const int width, const int height, const std::vector<uint8_t>& pixels) {
    std::string pgm{"P5 " + std::to_string(width) + " " + std::to_string(height) + " 255\n"};
    AppendBytes(pgm, pixels.data(), pixels.size());
    return pgm;
}

inline std::string Base64(const std::string_view data) {
    constexpr std::string_view alphabet{"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/"};
    std::string out{};
    for (std::size_t i{0}; i < data.size(); i += 3) {
        uint32_t group{0};
        for (std::size_t j{0}; j < 3; ++j) {
            group = (group << 8) | (i + j < data.size() ? static_cast<uint8_t>(data[i + j]) : 0u);
        }
        for (std::size_t j{0}; j < 4; ++j) {
            out.push_back(i + j <= data.size() ? alphabet[(group >> (18 - 6 * j)) & 63] : '=');
        }
    }
    return out;
}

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

    [[nodiscard]] std::string ToJson() const {
        // Top-left, top-right, bottom-left, bottom-right. In glTF, (0, 0) is the top-left corner of a texture.
        constexpr float positions[]{-1, 1, 0, 1, 1, 0, -1, -1, 0, 1, -1, 0};
        constexpr float normals[]{0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1};
        constexpr float textureCoords[]{0, 0, 1, 0, 0, 1, 1, 1};
        constexpr uint16_t indices[]{0, 2, 1, 1, 2, 3};
        std::string buffer{};
        AppendBytes(buffer, positions, sizeof(positions));
        AppendBytes(buffer, normals, sizeof(normals));
        AppendBytes(buffer, textureCoords, sizeof(textureCoords));
        AppendBytes(buffer, indices, sizeof(indices));

        std::string meshes{};
        for (const auto& materials : Meshes) {
            std::string primitives{};
            for (const int material : materials) {
                primitives += (primitives.empty() ? "" : ", ") +
                              std::string{R"({"attributes": {"POSITION": 0, "NORMAL": 1, "TEXCOORD_0": 2}, "indices": 3, "material": )"} +
                              std::to_string(material) + "}";
            }
            meshes += (meshes.empty() ? "" : ", ") + std::string{R"({"primitives": [)"} + primitives + "]}";
        }

        std::string json{R"({"asset": {"version": "2.0"}, "scene": 0, "scenes": [{"nodes": [)" + RootNodes + "]}]"};
        json += R"(, "nodes": [)" + Nodes + "]";
        json += R"(, "meshes": [)" + meshes + "]";
        json += R"(, "materials": [)" + Materials + "]";
        if (!ImageUri.empty()) {
            json += R"(, "images": [{"uri": ")" + ImageUri + R"("}], "textures": [{"source": 0}])";
        }
        json += R"(, "buffers": [{"byteLength": )" + std::to_string(buffer.size()) +
                R"(, "uri": "data:application/octet-stream;base64,)" + Base64(buffer) + R"("}])";
        json += R"(, "bufferViews": [{"buffer": 0, "byteOffset": 0, "byteLength": 48}, {"buffer": 0, "byteOffset": 48, "byteLength": 48},)"
                R"( {"buffer": 0, "byteOffset": 96, "byteLength": 32}, {"buffer": 0, "byteOffset": 128, "byteLength": 12}])";
        json += R"(, "accessors": [)"
                R"({"bufferView": 0, "componentType": 5126, "count": 4, "type": "VEC3", "min": [-1, -1, 0], "max": [1, 1, 0]},)"
                R"({"bufferView": 1, "componentType": 5126, "count": 4, "type": "VEC3"},)"
                R"({"bufferView": 2, "componentType": 5126, "count": 4, "type": "VEC2"},)"
                R"({"bufferView": 3, "componentType": 5123, "count": 6, "type": "SCALAR"}]})";
        return json;
    }
};

}
