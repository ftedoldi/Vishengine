#pragma once

#include "DataStructures/Frustum.h"

// What a camera sees, in world space. Written by CameraSystem.
struct ViewFrustum {
    Frustum Value{};
};
