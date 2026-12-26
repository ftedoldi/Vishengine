#pragma once

#include "AssetStores/AssetLibrary.h"
#include "AssetStores/Handle.h"
#include "AssetStores/MeshStore.h"
#include "Components/RenderingComponents.h"
#include "Coordinates/Transform.h"
#include "Core/App/RenderPipeline.h"
#include "Core/Raycaster.h"
#include "Platform/Gpu/Framebuffer.h"
#include "Rendering/FramebufferStore.h"
#include "Rendering/PipelineSet.h"
#include "Resources/MeshPicking.h"
#include "Shaders/GlslShaders/Common/SceneConstants.h"
#include "Support/GpuTest.h"
#include "Support/TestDrawable.h"

#include <entt/entt.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include <array>
#include <memory>
#include <optional>

constexpr glm::vec4 Red{1.f, 0.f, 0.f, 1.f};
constexpr glm::vec4 Green{0.f, 1.f, 0.f, 1.f};
constexpr glm::vec4 White{1.f};

/**
 * \brief Finds the light of a color that a display shows.
 * \param shown A component of the color, from 0 to 1.
 * \return How much light it is, from 0 to 1.
 */
[[nodiscard]] float LightOf(float shown);

/**
 * \brief Finds what a pixel is for an amount of light.
 * \param light The light, from 0 to 1.
 * \return A component of the pixel, from 0 to 255, before it is rounded.
 */
[[nodiscard]] float PixelOf(float light);

/**
 * \brief Draws small scenes with the whole pipeline, to check the pixels. The main camera is at the origin, looks down -Z
 *  and has a field of view of 90 degrees: at a distance d it sees from -d to d on both axes. The background is blue.
 */
class RenderPipelineTest : public GpuTest {
protected:
    void SetUp() override;

    void TearDown() override;

#pragma region Scene

    /**
     * \brief Adds a view that shows a layer.
     * \param viewpoint What the scene is seen from.
     * \param framebuffer Where it is drawn.
     * \param layer The layer.
     * \return The entity of the view.
     */
    entt::entity AddView(entt::entity viewpoint, Handle<Framebuffer> framebuffer, RenderLayer layer);

    /**
     * \brief Makes a mesh with a plain color.
     * \param geometry The geometry of the mesh.
     * \param color The color of the material.
     * \return The mesh and the material.
     */
    TestDrawable MakeDrawable(RawMeshData&& geometry, glm::vec4 color);

    /**
     * \brief Makes a quad of 2 x 2 on the XY plane, which faces +Z.
     * \param color The color of the material.
     * \return The mesh and the material.
     */
    TestDrawable MakeQuadMesh(glm::vec4 color);

    /**
     * \brief Adds an entity that is drawn.
     * \param drawable What it is drawn with.
     * \param transform Where it is, in the world.
     * \return The entity.
     */
    entt::entity AddInstance(const TestDrawable& drawable, const Transform& transform);

    /**
     * \brief Adds the quad of MakeQuadMesh().
     * \param color The color of the quad.
     * \param position Where its center is.
     * \param scale How large it is.
     * \return The entity.
     */
    entt::entity AddQuad(glm::vec4 color, glm::vec3 position, float scale = 1.f);

#pragma endregion

#pragma region Lights

    /**
     * \brief Makes a light shine in a direction, from the next frame.
     * \param light The entity of the light.
     * \param direction Where it shines, of any length.
     */
    void Point(entt::entity light, glm::vec3 direction);

    /**
     * \brief Adds a directional light without highlights.
     * \param direction Where it shines, of any length.
     * \param diffuse Its diffuse color.
     * \return The entity.
     */
    entt::entity AddDirectionalLight(glm::vec3 direction, glm::vec3 diffuse);

    /**
     * \brief Makes the same light come from every direction. The views do not show the sky: they have no layer for it.
     * \param color The color of the sky, as a display shows it.
     */
    void SetSky(glm::vec3 color);

    /**
     * \brief Shows the materials with their plain color: the sky is white.
     */
    void AddAmbientLight();

    /**
     * \brief Adds a point light.
     * \param position Where it is.
     * \param diffuse Its diffuse color.
     * \return The entity.
     */
    entt::entity AddPointLight(glm::vec3 position, glm::vec3 diffuse = glm::vec3{1.f});

    /**
     * \brief Gives a light its shadow maps, as the engine does.
     * \param light The entity of the light.
     */
    void AddShadows(entt::entity light);

    /**
     * \brief Takes the shadow maps away.
     */
    void RemoveShadows();

#pragma endregion

#pragma region Drawing

    /**
     * \brief Updates what the drawing needs, and draws a frame.
     */
    void RenderFrame();

    /**
     * \brief Draws a frame.
     * \param framebuffer The view to look at.
     * \return What is in the view, with row 0 at the bottom.
     */
    PixelImage Render(Handle<Framebuffer> framebuffer = MainView);

    /**
     * \brief Says how large the panel of a view is, from the next frame.
     * \param framebuffer The view.
     * \param size Its width and its height, in pixels.
     */
    void ResizeViewport(Handle<Framebuffer> framebuffer, glm::ivec2 size);

    /**
     * \brief Tells whether nothing is drawn in a pixel.
     * \param pixel The pixel.
     * \return Whether it is of the color of the background.
     */
    [[nodiscard]] static bool IsBackground(const Pixel& pixel);

#pragma endregion

#pragma region Picking

    /**
     * \brief Gives what is asked of the picking, and its answer.
     * \return The resource of the scene.
     */
    MeshPicking& Picking();

    /**
     * \brief Asks for the mesh in the center of a pixel.
     * \param x The column of the pixel.
     * \param y The row of the pixel, from the bottom.
     */
    void RequestPick(int x, int y);

    /**
     * \brief Asks for the mesh in the center of a pixel, and draws a frame to have the answer.
     * \param x The column of the pixel.
     * \param y The row of the pixel, from the bottom.
     * \return What was hit, nothing on the background.
     */
    std::optional<RaycastHit> Pick(int x, int y);

    /**
     * \brief Asks for the entity in the center of a pixel, and draws a frame to have the answer.
     * \param x The column of the pixel.
     * \param y The row of the pixel, from the bottom.
     * \return The entity, null on the background.
     */
    entt::entity PickEntity(int x, int y);

#pragma endregion

    /**
     * \brief The width and the height of the views.
     */
    static constexpr int ViewSize{64};

    // In the order they are added.
    static constexpr Handle<Framebuffer> MainView{0, 1};
    static constexpr Handle<Framebuffer> DebugOutput{1, 1};
    static constexpr std::array<Handle<Framebuffer>, VE::Scene::ShadowCascadeCount> ShadowMaps{{{2, 1}, {3, 1}, {4, 1}, {5, 1}}};

    entt::registry Registry{};
    FramebufferStore Framebuffers{};
    std::unique_ptr<PipelineSet> Pipelines{};
    std::unique_ptr<AssetLibrary> Assets{};
    std::unique_ptr<RenderPipeline> Renderer{};
    entt::entity CameraEntity{};
    entt::entity ViewEntity{};
};
