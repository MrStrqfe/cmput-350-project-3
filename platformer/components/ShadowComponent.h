#pragma once

#include <algorithm>

// A shadow creature. It drifts through rock toward the player, slower in light,
// and burns away (dissolve 0 -> 1) the longer it stays lit. In the dark it slowly recovers
struct ShadowComponent {
    float speed = 2.2f;         // world units per frame, in full darkness
    float aggroRadius = 420.0f; // starts chasing the player within this distance
    float dissolve = 0.0f;      // 0 = whole, 1 = gone
    float oilDamage = 20.0f;    // oil lost when it touches the player
    int hitCooldown = 0;        // frames until it can hurt the player again
};

inline constexpr float kDissolveFrames = 45.0f;     // frames at the centre of a light to burn away
inline constexpr float kRecoverFrames = 240.0f;     // frames in the dark to recover fully

// One frame of light. lightIntensity is 0 (dark) to 1 (centre of a light)
inline void UpdateDissolve(ShadowComponent& shadow, float lightIntensity) {
    if (lightIntensity > 0.0f) {
        shadow.dissolve += lightIntensity / kDissolveFrames;
    } else {
        shadow.dissolve = std::max(0.0f, shadow.dissolve - 1.0f / kRecoverFrames);
    }
}

inline bool IsDissolved(const ShadowComponent& shadow) {
    return shadow.dissolve >= 1.0f;
}