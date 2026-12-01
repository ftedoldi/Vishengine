#pragma once

// The mouse buttons that went down in the viewport: their drag goes on until they are released, even out of it.
struct EditorCameraCapture {
    bool RightButton{false};
    bool MiddleButton{false};
};
