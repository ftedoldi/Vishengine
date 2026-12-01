#include "Editor/EditorApplication.h"
#include "Platform/CommandLine.h"

int main(const int argc, char** argv) {
    // An optional model path can be passed on the command line; otherwise the bundled default scene is loaded.
    EditorApplication editor{CommandLine::GetModelPath(argc, argv)};
    editor.Update();
    return 0;
}
