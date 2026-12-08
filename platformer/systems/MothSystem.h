#pragma once

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <iostream>
#include <vector>

#include "../Boids.h"
#include "../Game.h"
#include "../Lighting.h"
#include "../Quadtree.h"
#include "InputComponent.h"
#include "LightSystem.h"
#include "LocationComponent.h"
#include "MovementComponent.h"
#include "SystemManager.h"

// Flocks the moths. Every frame it puts all moths in a quadtree, then each one
// steers by the neighbours the tree finds and toward the nearest light in range
// (or home if there is none). Press T to print the tree's neighbour search time
// next to the naive O(n^2) search, for the slides
class MothSystem : public ECSEngine::System<COMPONENTS> {
public:
    explicit MothSystem(BoidParams params = {}) : mParams(params) {}

    const std::string& GetName() const override {
        static const std::string name("MothSystem");
        return name;
    }

    ECSEngine::tSystemReturn Run(EngineViewT*, Scene* scene) override {
        auto& entities = scene->GetEntityManager();
        CollectLights(entities, mLights);
        Snapshot(entities);

        for (std::size_t m = 0; m < mBoids.size(); ++m) {
            const Boid& self = mBoids[m];
            mFound.clear();
            mTree.Query(self.pos, mParams.neighbourRadius, mFound);
            mNeighbours.clear();
            for (std::size_t other : mFound) {
                if (other != m) {
                    mNeighbours.push_back(mBoids[other]);
                }
            }
            const ECSEngine::Point2D steer = BoidSteer(self, mNeighbours, Target(self.pos, mHomes[m]), mParams);
            entities.GetComponent<ECSEngine::MovementComponent>(mIds[m]).velocity =
                Limit(VecAdd(self.vel, steer), mParams.maxSpeed);
        }

        const ECSEngine::InputComponent* input = FindInput(*scene);
        if (input && JustPressed(*input, kKeyTimings)) {
            PrintTimings();
        }
        return ECSEngine::kContinue;
    }

private:
    // Copies every moth into mBoids, then builds the tree, so they all steer from the same frame
    void Snapshot(ECSEngine::EntityManager<COMPONENTS>& entities) {
        mBoids.clear();
        mIds.clear();
        mHomes.clear();
        auto& moths = entities.GetComponentStorage<MothComponent>();
        for (std::size_t i = 0; i < moths.mStorage.size(); ++i) {
            const ECSEngine::EntityID id = moths.mOwner[i];
            if (!moths.mValid[i] || !entities.HasComponent<ECSEngine::LocationComponent>(id) ||
                !entities.HasComponent<ECSEngine::MovementComponent>(id)) {
                continue;
            }
            const ECSEngine::Point2D pos = entities.GetComponent<ECSEngine::LocationComponent>(id).loc;
            mBoids.push_back({pos, entities.GetComponent<ECSEngine::MovementComponent>(id).velocity});
            mIds.push_back(id);
            mHomes.push_back(moths.mStorage[i].home);
        }
        BuildTree();
    }

    // Fits the tree's root box around every moth, then inserts them
    void BuildTree() {
        float minX = 0.0f, minY = 0.0f, maxX = 0.0f, maxY = 0.0f;
        if (!mBoids.empty()) {
            minX = maxX = mBoids[0].pos.x;
            minY = maxY = mBoids[0].pos.y;
        }
        for (const Boid& boid : mBoids) {
            minX = std::min(minX, boid.pos.x);
            maxX = std::max(maxX, boid.pos.x);
            minY = std::min(minY, boid.pos.y);
            maxY = std::max(maxY, boid.pos.y);
        }
        constexpr float kPad = 1.0f;  // so the box is never 0 wide
        mTree.Clear(ECSEngine::Rect{ECSEngine::Point2D(minX - kPad, minY - kPad),
                                    maxX - minX + 2 * kPad, maxY - minY + 2 * kPad});
        for (std::size_t i = 0; i < mBoids.size(); ++i) {
            mTree.Insert(mBoids[i].pos, i);
        }
    }

    // The nearest light within lightRange, or home if none is
    ECSEngine::Point2D Target(ECSEngine::Point2D pos, ECSEngine::Point2D home) const {
        float best = mParams.lightRange * mParams.lightRange;
        ECSEngine::Point2D target = home;
        for (const LightSample& light : mLights) {
            const float d = DistanceSquared(light.pos, pos);
            if (d < best) {
                best = d;
                target = light.pos;
            }
        }
        return target;
    }

    // Times one neighbour search for every moth: quadtree vs checking every pair.
    // Both counts include each moth finding itself, so they should match
    void PrintTimings() {
        using Clock = std::chrono::steady_clock;
        const float radiusSquared = mParams.neighbourRadius * mParams.neighbourRadius;
        std::size_t treePairs = 0;
        std::size_t naivePairs = 0;

        const auto start = Clock::now();
        for (const Boid& boid : mBoids) {
            mFound.clear();
            mTree.Query(boid.pos, mParams.neighbourRadius, mFound);
            treePairs += mFound.size();
        }
        const auto middle = Clock::now();
        for (const Boid& a : mBoids) {
            for (const Boid& b : mBoids) {
                if (DistanceSquared(a.pos, b.pos) <= radiusSquared) {
                    ++naivePairs;
                }
            }
        }
        const auto end = Clock::now();

        using Micros = std::chrono::duration<double, std::micro>;
        std::cout << mBoids.size() << " moths, neighbour search: quadtree "
                  << Micros(middle - start).count() << " us, naive "
                  << Micros(end - middle).count() << " us (" << treePairs << " vs "
                  << naivePairs << " pairs)\n";
    }

    BoidParams mParams;
    Quadtree<std::size_t> mTree;        // index into mBoids
    // Kept between frames to reuse memory
    std::vector<LightSample> mLights;
    std::vector<Boid> mBoids;
    std::vector<ECSEngine::EntityID> mIds;
    std::vector<ECSEngine::Point2D> mHomes;
    std::vector<std::size_t> mFound;
    std::vector<Boid> mNeighbours;
};