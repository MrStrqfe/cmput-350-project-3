#pragma once

#include "MathUtil.h"

namespace ECSEngine {

// location for respawning
struct RespawnComponent {
    Point2D loc;
    int uses = 0;   // times the entity has been sent back here, i.e. how often it died
};

}  // namespace ECSEngine