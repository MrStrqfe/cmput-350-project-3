#pragma once

#include <random>
#include <utility>
#include <vector>

#include "../Game.h"
#include "../Interact.h"
#include "../Particles.h"
#include "CollisionComponent.h"
#include "SpriteComponent.h"
#include "SystemManager.h"

// Ages and fades every particle, removing it when its life ends. Spawns the bursts
// other systems requested, plus two emitters of its own: embers rising from the
// lantern and a puff of dust when the player lands
class ParticleSystem : public ECSEngine::System<COMPONENTS> {
public:
    // sprite is a plain white square that particles tint; seed makes runs repeatable
    explicit ParticleSystem(ECSEngine::SpriteID sprite, unsigned int seed = 350) : mSprite(sprite), mRng(seed) {}

    const std::string& GetName() const override {
        static const std::string name("ParticleSystem");
        return name;
    }

    ECSEngine::tSystemReturn Run(EngineViewT*, Scene* scene) override {
        auto& entities = scene->GetEntityManager();
        Age(entities);
        SpawnRequested(entities);
        EmitEmbers(entities);
        EmitLandingDust(entities);
        return ECSEngine::kContinue;
    }

private:
    static constexpr unsigned int kEmberInterval = 6;   // frames between embers

    void Age(ECSEngine::EntityManager<COMPONENTS>& entities) {
        auto& particles = entities.GetComponentStorage<ParticleComponent>();
        for (std::size_t i = 0; i < particles.mStorage.size(); ++i) {
            if (!particles.mValid[i]) {
                continue;
            }
            const ECSEngine::EntityID id = particles.mOwner[i];
            ParticleComponent& particle = particles.mStorage[i];
            if (--particle.life <= 0) {
                mDead.push_back(id);
                continue;
            }
            if (entities.HasComponent<ECSEngine::SpriteComponent>(id)) {
                const float t = 1.0f - static_cast<float>(particle.life) / static_cast<float>(particle.maxLife);
                entities.GetComponent<ECSEngine::SpriteComponent>(id).tint =
                    LerpColor(particle.startColor, particle.endColor, t);
            }
        }
        RemoveDead(entities);
    }

    // Copies out every request and removes it before spawning, since spawning adds components
    void SpawnRequested(ECSEngine::EntityManager<COMPONENTS>& entities) {
        auto& requests = entities.GetComponentStorage<BurstComponent>();
        for (std::size_t i = 0; i < requests.mStorage.size(); ++i) {
            if (!requests.mValid[i]) {
                continue;
            }
            const ECSEngine::EntityID id = requests.mOwner[i];
            if (entities.HasComponent<ECSEngine::LocationComponent>(id)) {
                mQueued.emplace_back(entities.GetComponent<ECSEngine::LocationComponent>(id).loc, requests.mStorage[i].params);
            }
            mDead.push_back(id);
        }
        RemoveDead(entities);
        for (const auto& [at, params] : mQueued) {
            SpawnBurst(entities, at, params, mSprite, mRng);
        }
        mQueued.clear();
    }

    void EmitEmbers(ECSEngine::EntityManager<COMPONENTS>& entities) {
        if (++mFrame % kEmberInterval != 0) {
            return;
        }
        const auto player = FindPlayer(entities);
        if (!player) {
            return;
        }
        const ECSEngine::Rect box = PlayerBox(entities, *player);
        SpawnBurst(entities, {box.topLeft.x + box.width / 2.0f, box.topLeft.y + box.height * 0.3f},
                   kEmberBurst, mSprite, mRng);
    }

    // Dust at the player's feet on the frame onGround goes from false to true
    void EmitLandingDust(ECSEngine::EntityManager<COMPONENTS>& entities) {
        const auto player = FindPlayer(entities);
        if (!player) {
            return;
        }
        const bool onGround = entities.GetComponent<ECSEngine::CollisionComponent>(*player).onGround != 0;
        if (onGround && !mWasOnGround) {
            const ECSEngine::Rect box = PlayerBox(entities, *player);
            SpawnBurst(entities, {box.topLeft.x + box.width / 2.0f, box.topLeft.y + box.height},
                       kDustBurst, mSprite, mRng);
        }
        mWasOnGround = onGround;
    }

    void RemoveDead(ECSEngine::EntityManager<COMPONENTS>& entities) {
        for (ECSEngine::EntityID id : mDead) {
            entities.RemoveEntity(id);
        }
        mDead.clear();
    }

    ECSEngine::SpriteID mSprite;
    std::mt19937 mRng;
    unsigned int mFrame = 0;
    bool mWasOnGround = true;   // so the player doesn't puff dust on the first frame
    // Kept between frames to reuse memory
    std::vector<ECSEngine::EntityID> mDead;
    std::vector<std::pair<ECSEngine::Point2D, BurstParams>> mQueued;
};