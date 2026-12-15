#include "GUIDrawer.h"

#include "Editor/UI/EditorTheme.h"
#include "Platform/Paths.h"

#include "backends/imgui_impl_glfw.h"
#include "backends/imgui_impl_opengl3.h"
#include "imgui.h"
#include "ImGuizmo.h"

#include <glad/gl.h>

#include <algorithm>

GUIDrawer::GUIDrawer(GLFWwindow* const window,
                     const FramebufferStore* const framebuffers,
                     const EditorViewports& viewports,
                     const std::filesystem::path& assetsRoot)
    : _editorLayer{framebuffers, viewports, assetsRoot}
{
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();

    ImGuiIO& io{ImGui::GetIO()};
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
    // Windows can only be undocked by dragging their tab, not their empty area.
    io.ConfigWindowsMoveFromTitleBarOnly = true;

    // Keep the dock layout next to the executable rather than in whatever the working directory happens to be.
    _layoutFilePath = Paths::ToUtf8(Paths::GetExecutableDirectory() / "editor_layout.ini");
    io.IniFilename = _layoutFilePath.c_str();

    // Scale the UI on high-DPI monitors.
    float xScale{1.f};
    float yScale{1.f};
    glfwGetWindowContentScale(window, &xScale, &yScale);
    EditorTheme::LoadFonts();
    EditorTheme::Apply(std::max(xScale, yScale));

    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init("#version 460");
}

GUIDrawer::~GUIDrawer() {
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
}

#pragma region Frame

// Not static: the ImGui context is the one that this object made.
// NOLINTNEXTLINE(readability-convert-member-functions-to-static)
void GUIDrawer::BeginFrame() {
    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplGlfw_NewFrame();
    ImGui::NewFrame();
    ImGuizmo::BeginFrame();
}

void GUIDrawer::DrawUI(entt::registry& registry, entt::dispatcher& dispatcher) {
    // The scene has already been rendered into the offscreen framebuffers by this point,
    // so the panels display this frame's images.
    _editorLayer.OnRender(dispatcher, registry);
}

// Not static: the ImGui context is the one that this object made.
// NOLINTNEXTLINE(readability-convert-member-functions-to-static)
void GUIDrawer::Render() {
    ImGui::Render();

    // Draw the UI onto the window's default framebuffer.
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    const auto* const drawData{ImGui::GetDrawData()};
    glViewport(0, 0, static_cast<GLsizei>(drawData->DisplaySize.x * drawData->FramebufferScale.x),
               static_cast<GLsizei>(drawData->DisplaySize.y * drawData->FramebufferScale.y));
    glDisable(GL_DEPTH_TEST);
    const auto& clearColor{EditorTheme::Colors::BackgroundDark};
    glClearColor(clearColor.x, clearColor.y, clearColor.z, 1.f);
    glClear(GL_COLOR_BUFFER_BIT);
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
}

#pragma endregion
