#pragma once

#include "MathUtil.h"

namespace ECSEngine {

struct CameraComponent {
    Point2D position;      // [world coordinates] position in world coordinates
    float worldUnitsPerPixel;
    Rect hardExclusion;    // [screen coordinates] Horizontal area where the camera is not allowed to go
                           // (negative of this rect)
    Rect softExclusion;    // [screen coordinates] Horizontal area where the camera is allowed to go (but will
                           // scroll out)
    float speed;

    bool followY{false};  // boolean for determining if y-axis should be followed by the camera
    Rect hardExclusionY;  // [screen coordinates] Vertical area where the camera is not allowed to go
                          // (negative of this rect)
    Rect softExclusionY;  // [screen coordinates] Vertical area where the camera is allowed to go (but will
                          // scroll out)

};

}  // namespace ECSEngine
