#include "EditorTheme.h"

#include "Core/Log.h"
#include "Platform/Paths.h"

#include <filesystem>

namespace EditorTheme {

namespace {

Fonts g_fonts{};

ImFont* LoadFont(const std::filesystem::path& path, const float size) {
    std::error_code error{};
    if (!std::filesystem::exists(path, error)) {
        Log::Warning("Editor font not found: {}", Paths::ToUtf8(path));
        return nullptr;
    }
    return ImGui::GetIO().Fonts->AddFontFromFileTTF(Paths::ToUtf8(path).c_str(), size);
}

constexpr ImVec4 WithAlpha(const ImVec4 color, const float alpha) {
    return ImVec4{color.x, color.y, color.z, alpha};
}

}

const Fonts& GetFonts() {
    return g_fonts;
}

#pragma region Setup

void LoadFonts() {
    const auto fontsDirectory{Paths::GetFontsDirectory()};

    // The first font added becomes ImGui's default font.
    g_fonts.Regular = LoadFont(fontsDirectory / "Roboto-Medium.ttf", FontSize);
    if (!g_fonts.Regular) {
        g_fonts.Regular = ImGui::GetIO().Fonts->AddFontDefault();
    }

    g_fonts.Mono = LoadFont(fontsDirectory / "Cousine-Regular.ttf", FontSize);
    if (!g_fonts.Mono) {
        g_fonts.Mono = g_fonts.Regular;
    }
}

void Apply(const float dpiScale) {
    ImGuiStyle& style{ImGui::GetStyle()};
    style = ImGuiStyle{};

    // Metrics.
    style.WindowPadding            = ImVec2{10.f, 10.f};
    style.FramePadding             = ImVec2{8.f, 5.f};
    style.CellPadding              = ImVec2{6.f, 4.f};
    style.ItemSpacing              = ImVec2{8.f, 6.f};
    style.ItemInnerSpacing         = ImVec2{6.f, 4.f};
    style.IndentSpacing            = 14.f;
    style.ScrollbarSize            = 11.f;
    style.GrabMinSize              = 10.f;

    style.WindowBorderSize         = 1.f;
    style.ChildBorderSize          = 1.f;
    style.PopupBorderSize          = 1.f;
    style.FrameBorderSize          = 0.f;
    style.TabBorderSize            = 0.f;
    style.TabBarBorderSize         = 1.f;
    style.TabBarOverlineSize       = 2.f;
    style.DockingSeparatorSize     = 2.f;
    style.SeparatorTextBorderSize  = 1.f;
    style.ImageBorderSize          = 0.f;

    style.WindowRounding           = 6.f;
    style.ChildRounding            = 4.f;
    style.FrameRounding            = 4.f;
    style.PopupRounding            = 6.f;
    style.ScrollbarRounding        = 6.f;
    style.GrabRounding             = 4.f;
    style.TabRounding              = 4.f;

    style.WindowTitleAlign         = ImVec2{0.f, 0.5f};
    style.WindowMenuButtonPosition = ImGuiDir_None;
    style.SeparatorTextAlign       = ImVec2{0.f, 0.5f};
    style.SeparatorTextPadding     = ImVec2{0.f, 4.f};
    style.TreeLinesFlags           = ImGuiTreeNodeFlags_DrawLinesToNodes;
    style.TreeLinesSize            = 1.f;

    style.FontSizeBase             = FontSize;

    // Colors.
    using namespace Colors;
    constexpr ImVec4 surface{0.135f, 0.140f, 0.160f, 1.f};
    constexpr ImVec4 border{0.200f, 0.208f, 0.235f, 1.f};
    constexpr ImVec4 frame{0.175f, 0.182f, 0.208f, 1.f};
    constexpr ImVec4 frameHovered{0.215f, 0.224f, 0.255f, 1.f};
    constexpr ImVec4 frameActive{0.245f, 0.256f, 0.292f, 1.f};

    ImVec4* const c{style.Colors};
    c[ImGuiCol_Text]                      = Text;
    c[ImGuiCol_TextDisabled]              = TextMuted;
    c[ImGuiCol_WindowBg]                  = Background;
    c[ImGuiCol_ChildBg]                   = ImVec4{0.f, 0.f, 0.f, 0.f};
    c[ImGuiCol_PopupBg]                   = WithAlpha(surface, 0.98f);
    c[ImGuiCol_Border]                    = border;
    c[ImGuiCol_BorderShadow]              = ImVec4{0.f, 0.f, 0.f, 0.f};

    c[ImGuiCol_FrameBg]                   = frame;
    c[ImGuiCol_FrameBgHovered]            = frameHovered;
    c[ImGuiCol_FrameBgActive]             = frameActive;

    c[ImGuiCol_TitleBg]                   = BackgroundDark;
    c[ImGuiCol_TitleBgActive]             = BackgroundDark;
    c[ImGuiCol_TitleBgCollapsed]          = BackgroundDark;
    c[ImGuiCol_MenuBarBg]                 = BackgroundDark;

    c[ImGuiCol_ScrollbarBg]               = ImVec4{0.f, 0.f, 0.f, 0.f};
    c[ImGuiCol_ScrollbarGrab]             = ImVec4{0.28f, 0.29f, 0.33f, 1.f};
    c[ImGuiCol_ScrollbarGrabHovered]      = ImVec4{0.36f, 0.37f, 0.42f, 1.f};
    c[ImGuiCol_ScrollbarGrabActive]       = ImVec4{0.42f, 0.44f, 0.50f, 1.f};

    c[ImGuiCol_CheckMark]                 = Accent;
    c[ImGuiCol_SliderGrab]                = Accent;
    c[ImGuiCol_SliderGrabActive]          = AccentHovered;

    c[ImGuiCol_Button]                    = frame;
    c[ImGuiCol_ButtonHovered]             = frameHovered;
    c[ImGuiCol_ButtonActive]              = frameActive;

    c[ImGuiCol_Header]                    = WithAlpha(Accent, 0.28f);
    c[ImGuiCol_HeaderHovered]             = WithAlpha(Accent, 0.18f);
    c[ImGuiCol_HeaderActive]              = WithAlpha(Accent, 0.38f);

    c[ImGuiCol_Separator]                 = border;
    c[ImGuiCol_SeparatorHovered]          = WithAlpha(Accent, 0.70f);
    c[ImGuiCol_SeparatorActive]           = Accent;

    c[ImGuiCol_ResizeGrip]                = ImVec4{0.f, 0.f, 0.f, 0.f};
    c[ImGuiCol_ResizeGripHovered]         = WithAlpha(Accent, 0.60f);
    c[ImGuiCol_ResizeGripActive]          = Accent;
    c[ImGuiCol_InputTextCursor]           = Text;

    c[ImGuiCol_Tab]                       = BackgroundDark;
    c[ImGuiCol_TabHovered]                = frameHovered;
    c[ImGuiCol_TabSelected]               = Background;
    c[ImGuiCol_TabSelectedOverline]       = Accent;
    c[ImGuiCol_TabDimmed]                 = BackgroundDark;
    c[ImGuiCol_TabDimmedSelected]         = Background;
    c[ImGuiCol_TabDimmedSelectedOverline] = ImVec4{0.f, 0.f, 0.f, 0.f};

    c[ImGuiCol_DockingPreview]            = WithAlpha(Accent, 0.45f);
    c[ImGuiCol_DockingEmptyBg]            = BackgroundDark;

    c[ImGuiCol_PlotLines]                 = Accent;
    c[ImGuiCol_PlotLinesHovered]          = AccentHovered;
    c[ImGuiCol_PlotHistogram]             = Accent;
    c[ImGuiCol_PlotHistogramHovered]      = AccentHovered;

    c[ImGuiCol_TableHeaderBg]             = surface;
    c[ImGuiCol_TableBorderStrong]         = border;
    c[ImGuiCol_TableBorderLight]          = WithAlpha(border, 0.6f);
    c[ImGuiCol_TableRowBg]                = ImVec4{0.f, 0.f, 0.f, 0.f};
    c[ImGuiCol_TableRowBgAlt]             = ImVec4{1.f, 1.f, 1.f, 0.025f};

    c[ImGuiCol_TextLink]                  = AccentHovered;
    c[ImGuiCol_TextSelectedBg]            = WithAlpha(Accent, 0.35f);
    c[ImGuiCol_TreeLines]                 = border;
    c[ImGuiCol_DragDropTarget]            = Accent;
    c[ImGuiCol_DragDropTargetBg]          = WithAlpha(Accent, 0.12f);
    c[ImGuiCol_UnsavedMarker]             = Text;
    c[ImGuiCol_NavCursor]                 = Accent;
    c[ImGuiCol_NavWindowingHighlight]     = WithAlpha(Text, 0.70f);
    c[ImGuiCol_NavWindowingDimBg]         = ImVec4{0.f, 0.f, 0.f, 0.45f};
    c[ImGuiCol_ModalWindowDimBg]          = ImVec4{0.f, 0.f, 0.f, 0.55f};

    // High-DPI monitors: scale every metric and the fonts.
    if (dpiScale > 0.f && dpiScale != 1.f) {
        style.ScaleAllSizes(dpiScale);
        style.FontScaleDpi = dpiScale;
    }
}

#pragma endregion

}
