#include "PanelTest.h"

PanelTest::PanelTest() {
    EditorTheme::LoadFonts();
    EditorTheme::Apply(1.f);
}

void PanelTest::Show(IPanel& panel) {
    Gui.SetUI([this, &panel] {
        if (panel.IsVisible) {
            ImGui::SetNextWindowPos(ImVec2{0.f, 0.f});
            ImGui::SetNextWindowSize(ImVec2{900.f, 400.f});
            panel.OnRender(Dispatcher, Registry);
        }
    });
    Gui.Frame(3);
}
