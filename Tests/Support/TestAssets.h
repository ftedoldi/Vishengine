#pragma once

#include <glm/glm.hpp>

#include <cstdint>
#include <cstring>
#include <string>
#include <string_view>
#include <vector>

/**
 * \brief Makes small images and glTF models for the tests.
 */
namespace TestAssets {

/**
 * \brief A color with 4 channels of 8 bits.
 */
using Color = glm::u8vec4;

#pragma region Bytes

/**
 * \brief Adds bytes to a text.
 * \param out The text that gets longer.
 * \param data The first of the bytes.
 * \param size How many bytes to add.
 */
void AppendBytes(std::string& out, const void* data, std::size_t size);

/**
 * \brief Adds a value to a text, as the bytes it is made of.
 * \tparam T The type of the value, which is only bytes.
 * \param out The text that gets longer.
 * \param value The value to add.
 */
template<typename T>
void Append(std::string& out, const T value) {
    AppendBytes(out, &value, sizeof(value));
}

#pragma endregion

#pragma region Images

/**
 * \brief Makes a BMP image of 24 or 32 bits.
 * \param width The width of the image, in pixels.
 * \param height The height of the image, in pixels.
 * \param pixels The colors, row after row from the top left corner.
 * \param hasAlpha Whether the image keeps the alpha channel.
 * \return The contents of the file.
 */
std::string MakeBmp(int width, int height, const std::vector<Color>& pixels, bool hasAlpha);

/**
 * \brief Makes a PGM image, which has only shades of gray.
 * \param width The width of the image, in pixels.
 * \param height The height of the image, in pixels.
 * \param pixels The shades, row after row from the top left corner.
 * \return The contents of the file.
 */
std::string MakeGrayscale(int width, int height, const std::vector<uint8_t>& pixels);

#pragma endregion

/**
 * \brief Writes bytes as Base64.
 * \param data The bytes.
 * \return The text.
 */
std::string Base64(std::string_view data);

/**
 * \brief A glTF model whose meshes are made of quads of side 2 on the XY plane, facing +Z.
 */
struct GltfQuads {
    /**
     * \brief The JSON of the array of the nodes, such as {"name": "Node", "mesh": 0}.
     */
    std::string Nodes{};

    /**
     * \brief The JSON of the list of the root nodes, such as 0, 1.
     */
    std::string RootNodes{"0"};

    /**
     * \brief For each mesh, the material of each of its quads.
     */
    std::vector<std::vector<int>> Meshes{{0}};

    /**
     * \brief The JSON of the array of the materials.
     */
    std::string Materials{R"({"pbrMetallicRoughness": {"baseColorFactor": [1, 1, 1, 1]}})"};

    /**
     * \brief The URI of the only image, which texture 0 is made of. Empty for no image.
     */
    std::string ImageUri{};

    /**
     * \brief Writes the model.
     * \return The contents of the glTF file.
     */
    [[nodiscard]] std::string ToJson() const;
};

}
