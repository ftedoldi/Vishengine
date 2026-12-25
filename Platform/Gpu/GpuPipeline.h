#pragma once

#include "Platform/Gpu/GpuFormat.h"
#include "Platform/Gpu/VulkanHandles.h"

#include <cstdint>
#include <filesystem>
#include <optional>
#include <vector>

class GpuDevice;

/**
 * \brief What a buffer of vertices holds for each vertex: one attribute, of floats, with nothing between a vertex and
 *  the next.
 */
enum class GpuVertexFormat : uint8_t {
    Float2,
    Float3,
};

/**
 * \brief What the vertices of a draw make: a triangle for every three of them, or a line for every two.
 */
enum class GpuTopology : uint8_t {
    Triangles,
    Lines,
};

/**
 * \brief How what is drawn goes with the colors that are there already.
 */
enum class GpuBlending : uint8_t {
    /**
     * \brief It replaces them.
     */
    None,

    /**
     * \brief It covers them as much as its alpha says.
     */
    Alpha,

    /**
     * \brief The colors add up, and the alpha that is there is multiplied by what the new one leaves: the order does not
     *  matter.
     */
    Accumulate,
};

/**
 * \brief Which depths are drawn, against the ones that are there.
 */
enum class GpuDepthTest : uint8_t {
    /**
     * \brief The nearer ones: see VE::DepthRange.
     */
    Greater,

    /**
     * \brief The same ones: for surfaces whose depths were drawn before.
     */
    Equal,
};

/**
 * \brief What a pipeline is run by: a draw, or a dispatch.
 */
enum class GpuPipelineKind : uint8_t {
    Graphics,
    Compute,
};

/**
 * \brief What a draw pipeline is told that is not in its shaders. The front of a triangle is counter-clockwise.
 */
struct GpuGraphicsState {
    /**
     * \brief The attribute that the vertex shader reads at each location, from the buffer that is bound at the same
     *  number. At most VE::Gpu::MaxVertexBuffers.
     */
    std::vector<GpuVertexFormat> VertexBuffers{};

    GpuTopology Topology{GpuTopology::Triangles};

    /**
     * \brief The formats of the images of colors that the pipeline draws on.
     */
    std::vector<GpuFormat> ColorFormats{};

    /**
     * \brief The format of the image of depths. Without one everything is drawn, and no depth is written.
     */
    std::optional<GpuFormat> DepthFormat{};

    /**
     * \brief What is drawn of what has an image of depths.
     */
    GpuDepthTest DepthTest{GpuDepthTest::Greater};

    /**
     * \brief What becomes of the colors that are there already, in every image of colors.
     */
    GpuBlending Blending{GpuBlending::None};

    /**
     * \brief Whether what is drawn hides what is drawn later behind it. Otherwise it is only hidden by what is there.
     */
    bool WritesDepth{true};

    /**
     * \brief How many samples each texel of the images has, as GpuImageSpec::Samples.
     */
    uint32_t Samples{1};

    /**
     * \brief Whether the alpha says how many samples of a texel are drawn, so that what a texture cuts out has smooth edges
     *  too.
     */
    bool AlphaToCoverage{false};
};

/**
 * \brief The shaders of a draw or a dispatch. They find their resources at the numbers of Bindings.h, and 128 bytes of
 *  push constants.
 */
class GpuPipeline {
public:
    /**
     * \brief Makes the pipeline of a dispatch. Throws when the shader cannot be read or used.
     * \param device The GPU device. It outlives the pipeline.
     * \param spirvFile The compiled compute shader.
     * \return The pipeline.
     */
    [[nodiscard]] static GpuPipeline Compute(GpuDevice& device, const std::filesystem::path& spirvFile);

    /**
     * \brief Makes the pipeline of a draw. Throws when a shader cannot be read or used.
     * \param device The GPU device. It outlives the pipeline.
     * \param vertexFile The compiled vertex shader.
     * \param fragmentFile The compiled fragment shader.
     * \param state What the pipeline is told that is not in its shaders.
     * \return The pipeline.
     */
    [[nodiscard]] static GpuPipeline Graphics(GpuDevice& device, const std::filesystem::path& vertexFile, const std::filesystem::path& fragmentFile,
                                              const GpuGraphicsState& state);

    ~GpuPipeline();

    GpuPipeline(const GpuPipeline&) = delete("a pipeline has one owner");

    GpuPipeline& operator=(const GpuPipeline&) = delete("a pipeline has one owner");

    GpuPipeline(GpuPipeline&& other) noexcept;

    GpuPipeline& operator=(GpuPipeline&& other) noexcept;

#pragma region Getters

    /**
     * \brief Gives the Vulkan pipeline.
     * \return The handle, valid while the pipeline lives.
     */
    [[nodiscard]] VkPipeline GetHandle() const;

    /**
     * \brief Tells what the pipeline is run by.
     * \return Whether it is of a draw or of a dispatch.
     */
    [[nodiscard]] GpuPipelineKind GetKind() const;

#pragma endregion

private:
    GpuPipeline(GpuDevice& device, VkPipeline pipeline, GpuPipelineKind kind);

    // Lets go of the pipeline, which commands that were recorded may still use.
    void _release();

    GpuDevice* _device{nullptr};

    VE::Vulkan::Unique<VkPipeline> _pipeline{};

    GpuPipelineKind _kind{GpuPipelineKind::Compute};
};
