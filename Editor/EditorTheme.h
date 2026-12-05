#pragma once

#include "imgui.h"

// Visual identity of the editor: colors, metrics and fonts.
namespace EditorTheme {

// Semantic colors used by the panels, in addition to the ImGui style colors.
namespace Colors {
    inline constexpr ImVec4 Accent{0.25f, 0.55f, 1.00f, 1.00f};
    inline constexpr ImVec4 AccentHovered{0.36f, 0.63f, 1.00f, 1.00f};
    inline constexpr ImVec4 AccentActive{0.18f, 0.45f, 0.90f, 1.00f};

    inline constexpr ImVec4 Text{0.90f, 0.91f, 0.93f, 1.00f};
    inline constexpr ImVec4 TextMuted{0.55f, 0.57f, 0.62f, 1.00f};

    inline constexpr ImVec4 Background{0.106f, 0.110f, 0.125f, 1.00f};
    inline constexpr ImVec4 BackgroundDark{0.075f, 0.078f, 0.090f, 1.00f};
    inline constexpr ImVec4 Overlay{0.06f, 0.065f, 0.075f, 0.78f};

    // Axis colors, matching the gizmo.
    inline constexpr ImVec4 AxisX{0.87f, 0.30f, 0.32f, 1.00f};
    inline constexpr ImVec4 AxisY{0.38f, 0.70f, 0.32f, 1.00f};
    inline constexpr ImVec4 AxisZ{0.27f, 0.50f, 0.95f, 1.00f};

    inline constexpr ImVec4 Info{0.62f, 0.66f, 0.74f, 1.00f};
    inline constexpr ImVec4 Warning{0.96f, 0.70f, 0.20f, 1.00f};
    inline constexpr ImVec4 Error{0.94f, 0.36f, 0.36f, 1.00f};

    // Icon tints per entity / asset kind.
    inline constexpr ImVec4 Mesh{0.45f, 0.70f, 1.00f, 1.00f};
    inline constexpr ImVec4 Light{1.00f, 0.80f, 0.35f, 1.00f};
    inline constexpr ImVec4 Camera{0.70f, 0.55f, 0.95f, 1.00f};
    inline constexpr ImVec4 Physics{1.00f, 0.60f, 0.10f, 1.00f};
    inline constexpr ImVec4 Folder{0.93f, 0.70f, 0.35f, 1.00f};
    inline constexpr ImVec4 File{0.62f, 0.65f, 0.72f, 1.00f};
}

// Base font size (in unscaled pixels) of the editor text.
inline constexpr float FontSize{15.f};

// Fonts loaded by LoadFonts(); null until then. Regular is the default UI font, Mono is used for logs and numbers.
struct Fonts {
    ImFont* Regular{};
    ImFont* Mono{};
};

[[nodiscard]] const Fonts& GetFonts();

#pragma region Setup

// Loads the editor fonts. Must be called once after ImGui::CreateContext(). Falls back to ImGui's built-in font when
// the font files cannot be found.
void LoadFonts();

// Applies the editor style; dpiScale is the monitor content scale (1 = 96 DPI).
void Apply(float dpiScale);

#pragma endregion

}
