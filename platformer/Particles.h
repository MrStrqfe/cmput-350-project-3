#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <random>

#include <SFML/Graphics/Color.hpp>

#include "Game.h"
#include "GravityComponent.h"
#include "LocationComponent.h"
#include "MovementComponent.h"
#include "SpriteComponent.h"

// Particle helpers and the game's burst types. Systems call RequestBurst;
// ParticleSystem is the only caller of SpawnBurst

inline constexpr std::size_t kMaxParticles = 400;
inline constexpr float kPi = 3.14159265f;
inline constexpr float kUp = -kPi / 2.0f;
inline constexpr float kAllAround = 2.0f * kPi;

// count, speed min/max, life min/max, start, end, size, gravity, angle, spread
inline const BurstParams kEmberBurst{1, 0.6f, 1.2f, 40, 70, {255, 190, 90}, {255, 80, 20, 0}, 5.0f, 0.0f, kUp, 0.8f};
inline const BurstParams kIgniteBurst{40, 2.0f, 6.0f, 30, 60, {255, 220, 120}, {255, 90, 20, 0}, 7.0f, 0.15f, kUp, 2.0f};
inline const BurstParams kPickupBurst{12, 1.5f, 4.0f, 20, 35, {255, 235, 140}, {255, 170, 40, 0}, 6.0f, 0.0f, 0.0f, kAllAround};
inline const BurstParams kFlareBurst{6, 1.5f, 4.0f, 15, 30, {255, 255, 255}, {200, 220, 255, 0}, 5.0f, 0.0f, 0.0f, kAllAround};
inline const BurstParams kFlarePopBurst{36, 4.0f, 8.0f, 18, 30, {255, 255, 255}, {255, 220, 150, 0}, 7.0f, 0.0f, 0.0f, kAllAround};
inline const BurstParams kAshBurst{30, 0.5f, 2.5f, 40, 80, {60, 20, 80}, {20, 0, 30, 0}, 7.0f, 0.05f, 0.0f, kAllAround};
inline const BurstParams kDustBurst{8, 1.0f, 2.5f, 15, 25, {170, 170, 170, 200}, {120, 120, 120, 0}, 6.0f, 0.0f, kUp, kPi};
inline const BurstParams kBeaconBurst{120, 3.0f, 9.0f, 50, 100, {255, 240, 180}, {255, 100, 20, 0}, 8.0f, 0.1f, kUp, 2.4f};

// a at t = 0, b at t = 1, every channel (alpha too) mixed in between
inline sf::Color LerpColor(sf::Color a, sf::Color b, float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    auto mix = [t](std::uint8_t x, std::uint8_t y) {
        return static_cast<std::uint8_t>(std::lround(x + (y - x) * t));
    };
    return {mix(a.r, b.r), mix(a.g, b.g), mix(a.b, b.b), mix(a.a, b.a)};
}

inline std::size_t CountParticles(ECSEngine::EntityManager<COMPONENTS>& entities) {
    const auto& particles = entities.GetComponentStorage<ParticleComponent>();
    return static_cast<std::size_t>(std::count(particles.mValid.begin(), particles.mValid.end(), true));
}

// Adds params.count particles centred on at, fewer if the scene would go over
// kMaxParticles. The same rng state always gives the same burst
inline void SpawnBurst(ECSEngine::EntityManager<COMPONENTS>& entities, ECSEngine::Point2D at,
                       const BurstParams& params, ECSEngine::SpriteID sprite, std::mt19937& rng) {
    const std::size_t live = CountParticles(entities);
    if (live >= kMaxParticles) {
        return;
    }
    const int count = std::min(params.count, static_cast<int>(kMaxParticles - live));

    std::uniform_real_distribution<float> speed(params.minSpeed, params.maxSpeed);
    std::uniform_real_distribution<float> angle(params.angle - params.spread / 2.0f, params.angle + params.spread / 2.0f);
    std::uniform_int_distribution<int> life(params.minLife, params.maxLife);
    const float half = params.size / 2.0f;

    for (int i = 0; i < count; ++i) {
        const float a = angle(rng);
        const float s = speed(rng);
        const int frames = life(rng);

        const ECSEngine::EntityID id = entities.CreateEntity("particle");
        entities.AddComponent(id, ECSEngine::LocationComponent{{at.x - half, at.y - half}});
        entities.AddComponent(id, ECSEngine::MovementComponent{{s * std::cos(a), s * std::sin(a)}});
        if (params.gravity > 0.0f) {
            entities.AddComponent(id, ECSEngine::GravityComponent{{0.0f, params.gravity}});
        }
        ECSEngine::SpriteComponent square{sprite, {{0.0f, 0.0f}, params.size, params.size}, true, kLayerWorld};
        square.tint = params.start;
        entities.AddComponent(id, square);
        entities.AddComponent(id, ParticleComponent{frames, frames, params.start, params.end});
    }
}

// Queues a burst at at, which ParticleSystem spawns on its next run.
// Safe from any system, but like any CreateEntity it may move component references
inline void RequestBurst(ECSEngine::EntityManager<COMPONENTS>& entities, ECSEngine::Point2D at, const BurstParams& params) {
    const ECSEngine::EntityID id = entities.CreateEntity("burst");
    entities.AddComponent(id, ECSEngine::LocationComponent{at});
    entities.AddComponent(id, BurstComponent{params});
}