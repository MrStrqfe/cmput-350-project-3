#pragma once

#include <chrono>
#include <cstddef>
#include <iostream>
#include <vector>

#include "../Boids.h"
#include "../Game.h"
#include "../Lighting.h"
#include "../SpatialHash.h"
#include "InputComponent.h"
#include "LightSystem.h"
#include "LocationComponent.h"
#include "MovementComponent.h"
#include "SystemManager.h"

// Flocks the moths. Every frame it puts all moths in a spatial hash, then each one
// steers by the neighbours the hash finds and toward the nearest light in range
// (or home if there is none). Press T to print the hash's neighbour search time
// next to the naive O(n^2) search, for the slides
class MothSystem : public ECSEngine::System<COMPONENTS> {
public:
    explicit MothSystem(BoidParams params = {}) : mParams(params), mHash(params.neighbourRadius) {}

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
            mHash.Query(self.pos, mParams.neighbourRadius, mFound);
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
    // Copies every moth into mBoids and the hash, so they all steer from the same frame
    void Snapshot(ECSEngine::EntityManager<COMPONENTS>& entities) {
        mBoids.clear();
        mIds.clear();
        mHomes.clear();
        mHash.Clear();
        auto& moths = entities.GetComponentStorage<MothComponent>();
        for (std::size_t i = 0; i < moths.mStorage.size(); ++i) {
            const ECSEngine::EntityID id = moths.mOwner[i];
            if (!moths.mValid[i] || !entities.HasComponent<ECSEngine::LocationComponent>(id) ||
                !entities.HasComponent<ECSEngine::MovementComponent>(id)) {
                continue;
            }
            const ECSEngine::Point2D pos = entities.GetComponent<ECSEngine::LocationComponent>(id).loc;
            mHash.Insert(pos, mBoids.size());
            mBoids.push_back({pos, entities.GetComponent<ECSEngine::MovementComponent>(id).velocity});
            mIds.push_back(id);
            mHomes.push_back(moths.mStorage[i].home);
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

    // Times one neighbour search for every moth: spatial hash vs checking every pair.
    // Both counts include each moth finding itself, so they should match
    void PrintTimings() {
        using Clock = std::chrono::steady_clock;
        const float radiusSquared = mParams.neighbourRadius * mParams.neighbourRadius;
        std::size_t hashPairs = 0;
        std::size_t naivePairs = 0;

        const auto start = Clock::now();
        for (const Boid& boid : mBoids) {
            mFound.clear();
            mHash.Query(boid.pos, mParams.neighbourRadius, mFound);
            hashPairs += mFound.size();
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
        std::cout << mBoids.size() << " moths, neighbour search: spatial hash "
                  << Micros(middle - start).count() << " us, naive "
                  << Micros(end - middle).count() << " us (" << hashPairs << " vs "
                  << naivePairs << " pairs)\n";
    }

    BoidParams mParams;
    SpatialHash<std::size_t> mHash;     // index into mBoids
    // Kept between frames to reuse memory
    std::vector<LightSample> mLights;
    std::vector<Boid> mBoids;
    std::vector<ECSEngine::EntityID> mIds;
    std::vector<ECSEngine::Point2D> mHomes;
    std::vector<std::size_t> mFound;
    std::vector<Boid> mNeighbours;
};