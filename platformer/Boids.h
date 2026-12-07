#pragma once

#include <cmath>
#include <optional>
#include <vector>

#include "MathUtil.h"

// Flocking (Reynolds boids) for the moths, with no engine state. Each rule asks
// for a desired velocity at full speed; the steering is the weighted sum of the
// changes toward those, clamped to maxForce

struct Boid {
    ECSEngine::Point2D pos;
    ECSEngine::Point2D vel;
};

struct BoidParams {
    float neighbourRadius = 72.0f;  // sees other boids within this distance
    float separationRadius = 36.0f; // moves away from boids closer than this (sprites are 24 wide)
    float separation = 2.5f;        // rule weights
    float alignment = 1.0f;
    float cohesion = 0.3f;
    float lightPull = 0.8f;
    float hoverRadius = 100.0f;     // inside this distance of its target a boid stops being pulled
    float lightRange = 400.0f;      // MothSystem ignores lights further than this
    float maxSpeed = 4.0f;          // world units per frame
    float maxForce = 0.2f;          // most the velocity can change in one frame
};

inline ECSEngine::Point2D VecAdd(ECSEngine::Point2D a, ECSEngine::Point2D b) { return {a.x + b.x, a.y + b.y}; }
inline ECSEngine::Point2D VecSub(ECSEngine::Point2D a, ECSEngine::Point2D b) { return {a.x - b.x, a.y - b.y}; }
inline ECSEngine::Point2D VecScale(ECSEngine::Point2D v, float s) { return {v.x * s, v.y * s}; }
inline float VecLength(ECSEngine::Point2D v) { return std::sqrt(v.x * v.x + v.y * v.y); }

// v with the given length, or zero if v is zero
inline ECSEngine::Point2D WithLength(ECSEngine::Point2D v, float length) {
    const float current = VecLength(v);
    return current > 0.0f ? VecScale(v, length / current) : ECSEngine::Point2D{};
}

// v, shortened to at most max
inline ECSEngine::Point2D Limit(ECSEngine::Point2D v, float max) {
    return VecLength(v) > max ? WithLength(v, max) : v;
}

// The change that turns self's velocity into full speed along direction (zero if no direction)
inline ECSEngine::Point2D SteerToward(const Boid& self, ECSEngine::Point2D direction, const BoidParams& params) {
    if (VecLength(direction) == 0.0f) {
        return {};
    }
    return VecSub(WithLength(direction, params.maxSpeed), self.vel);
}

// This frame's acceleration for self, at most maxForce. neighbours shouldn't include
// self; nearestLight, if given, pulls self toward it
inline ECSEngine::Point2D BoidSteer(const Boid& self, const std::vector<Boid>& neighbours,
                                    const std::optional<ECSEngine::Point2D>& nearestLight,
                                    const BoidParams& params) {
    ECSEngine::Point2D away;    // separation: sum of pushes from boids too close
    ECSEngine::Point2D heading; // alignment: sum of neighbours' velocities
    ECSEngine::Point2D centre;  // cohesion: sum of neighbours' positions
    int seen = 0;
    for (const Boid& other : neighbours) {
        const ECSEngine::Point2D offset = VecSub(self.pos, other.pos);
        const float distance = VecLength(offset);
        if (distance <= 0.0f || distance > params.neighbourRadius) {
            continue;
        }
        ++seen;
        heading = VecAdd(heading, other.vel);
        centre = VecAdd(centre, other.pos);
        if (distance < params.separationRadius) {
            away = VecAdd(away, VecScale(offset, 1.0f / (distance * distance)));  // closer pushes harder
        }
    }

    ECSEngine::Point2D steer = VecScale(SteerToward(self, away, params), params.separation);
    if (seen > 0) {
        const ECSEngine::Point2D middle = VecScale(centre, 1.0f / static_cast<float>(seen));
        steer = VecAdd(steer, VecScale(SteerToward(self, heading, params), params.alignment));
        steer = VecAdd(steer, VecScale(SteerToward(self, VecSub(middle, self.pos), params), params.cohesion));
    }
    // Pulled in only from outside hoverRadius: inside it the flock drifts loosely
    // instead of all piling onto one point
    if (nearestLight) {
        const ECSEngine::Point2D toLight = VecSub(*nearestLight, self.pos);
        if (VecLength(toLight) > params.hoverRadius) {
            steer = VecAdd(steer, VecScale(SteerToward(self, toLight, params), params.lightPull));
        }
    }
    return Limit(steer, params.maxForce);
}