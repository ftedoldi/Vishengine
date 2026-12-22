#pragma once

#include "imgui.h"

/**
 * \brief What the editor looks like: its colors, its sizes and its fonts.
 */
namespace EditorTheme {

/**
 * \brief The colors of the editor by what they mean, for the panels. The style of ImGui has the others.
 */
namespace Colors {
    inline constexpr ImVec4 Accent{0.25f, 0.55f, 1.00f, 1.00f};
    inline constexpr ImVec4 AccentHovered{0.36f, 0.63f, 1.00f, 1.00f};
    inline constexpr ImVec4 AccentActive{0.18f, 0.45f, 0.90f, 1.00f};

    inline constexpr ImVec4 Text{0.90f, 0.91f, 0.93f, 1.00f};
    inline constexpr ImVec4 TextMuted{0.55f, 0.57f, 0.62f, 1.00f};

    inline constexpr ImVec4 Background{0.106f, 0.110f, 0.125f, 1.00f};
    inline constexpr ImVec4 BackgroundDark{0.075f, 0.078f, 0.090f, 1.00f};

    /**
     * \brief Behind the text that is written over a view.
     */
    inline constexpr ImVec4 Overlay{0.06f, 0.065f, 0.075f, 0.78f};

    /**
     * \brief The X axis, red as in the gizmo.
     */
    inline constexpr ImVec4 AxisX{0.87f, 0.30f, 0.32f, 1.00f};

    /**
     * \brief The Y axis, green as in the gizmo.
     */
    inline constexpr ImVec4 AxisY{0.38f, 0.70f, 0.32f, 1.00f};

    /**
     * \brief The Z axis, blue as in the gizmo.
     */
    inline constexpr ImVec4 AxisZ{0.27f, 0.50f, 0.95f, 1.00f};

    inline constexpr ImVec4 Info{0.62f, 0.66f, 0.74f, 1.00f};
    inline constexpr ImVec4 Warning{0.96f, 0.70f, 0.20f, 1.00f};
    inline constexpr ImVec4 Error{0.94f, 0.36f, 0.36f, 1.00f};

    /**
     * \brief The icon of a mesh or of a model.
     */
    inline constexpr ImVec4 Mesh{0.45f, 0.70f, 1.00f, 1.00f};

    /**
     * \brief The icon of a light.
     */
    inline constexpr ImVec4 Light{1.00f, 0.80f, 0.35f, 1.00f};

    /**
     * \brief The icon of a camera or of an image.
     */
    inline constexpr ImVec4 Camera{0.70f, 0.55f, 0.95f, 1.00f};

    /**
     * \brief The icon of what the physics simulates.
     */
    inline constexpr ImVec4 Physics{1.00f, 0.60f, 0.10f, 1.00f};

    /**
     * \brief The icon of a folder.
     */
    inline constexpr ImVec4 Folder{0.93f, 0.70f, 0.35f, 1.00f};

    /**
     * \brief The icon of a file of no particular kind.
     */
    inline constexpr ImVec4 File{0.62f, 0.65f, 0.72f, 1.00f};
}

/**
 * \brief The size of the text, in pixels, before it is scaled for the monitor.
 */
inline constexpr float FontSize{15.f};

/**
 * \brief The fonts of the editor, null until LoadFonts().
 */
struct Fonts {
    /**
     * \brief The font of the user interface.
     */
    ImFont* Regular{};

    /**
     * \brief The font of the log and of the numbers, whose characters are all as wide.
     */
    ImFont* Mono{};
};

/**
 * \brief Gives the fonts of the editor.
 * \return The fonts, null until LoadFonts().
 */
[[nodiscard]] const Fonts& GetFonts();

#pragma region Setup

/**
 * \brief Loads the fonts of the editor. Called once, after ImGui::CreateContext(). When a file is not found, another
 *  font takes its place.
 */
void LoadFonts();

/**
 * \brief Gives the user interface the look of the editor.
 * \param dpiScale The scale of the monitor: 1 is 96 DPI.
 */
void Apply(float dpiScale);

#pragma endregion

}
