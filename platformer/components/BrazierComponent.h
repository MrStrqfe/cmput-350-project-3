#pragma once

// A checkpoint. Pressing E while touching it lights it: it glows, becomes the
// respawn point and refills the lantern. It can only be lit once

struct BrazierComponent {
    bool lit = false;
};