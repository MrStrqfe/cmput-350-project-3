#pragma once

#include <SFML/Graphics/Color.hpp>

// A short-lived coloured square. It fades from startColor to endColor over its life
// and is removed when life reaches 0. MovementSystem moves it; it never collides
struct ParticleComponent {
    int life;       // frames left
    int maxLife;
    sf::Color startColor;
    sf::Color endColor;
};

// What a burst looks like. Speeds are world units per frame, lives are frames,
// angles are radians (0 = right, -pi/2 = up)
struct BurstParams {
    int count;
    float minSpeed, maxSpeed;
    int minLife, maxLife;
    sf::Color start, end;
    float size;         // side of each square, world units
    float gravity;      // downward pull per frame, 0 = no gravity
    float angle;        // centre of the directions particles fly in
    float spread;       // width of that range, 2*pi = every direction
};

// A request for a burst at this entity's location. ParticleSystem spawns it
// and removes the request entity (see RequestBurst in Particles.h)
struct BurstComponent {
    BurstParams params;
};