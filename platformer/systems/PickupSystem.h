#pragma once

#include <algorithm>
#include <vector>

#include "../Game.h"
#include "../Interact.h"
#include "../Particles.h"
#include "RespawnComponent.h"
#include "SpriteComponent.h"
#include "SystemManager.h"

// Oil drops: touching one adds its oil to the lantern (up to full) and hides it.
// Every drop comes back when the player dies, so a retry has the same oil as the first try
class PickupSystem : public ECSEngine::System<COMPONENTS> {
public:
    const std::string& GetName() const override {
        static const std::string name("PickupSystem");
        return name;
    }

    ECSEngine::tSystemReturn Run(EngineViewT* engine, Scene* scene) override {
        auto& entities = scene->GetEntityManager();
        const auto player = FindPlayer(entities);
        if (!player) {
            return ECSEngine::kContinue;
        }
        if (entities.HasComponent<ECSEngine::RespawnComponent>(*player)) {
            const int deaths = entities.GetComponent<ECSEngine::RespawnComponent>(*player).uses;
            if (deaths != mDeaths) {
                mDeaths = deaths;
                RestoreAll(entities);
            }
        }
        const ECSEngine::Rect playerBox = PlayerBox(entities, *player);

        float oilGained = 0.0f;
        auto& pickups = entities.GetComponentStorage<PickupComponent>();
        for (std::size_t i = 0; i < pickups.mStorage.size(); ++i) {
            if (pickups.mValid[i] && !pickups.mStorage[i].taken &&
                SpriteOverlaps(entities, pickups.mOwner[i], playerBox)) {
                oilGained += pickups.mStorage[i].oil;
                pickups.mStorage[i].taken = true;
                mTaken.push_back(pickups.mOwner[i]);
            }
        }
        if (mTaken.empty()) {
            return ECSEngine::kContinue;
        }

        LanternComponent& lantern = entities.GetComponent<LanternComponent>(*player);
        lantern.oil = std::min(lantern.maxOil, lantern.oil + oilGained);
        engine->GetSoundManager().GetSound("star").play();


        for (ECSEngine::EntityID id : mTaken) {
            SetVisible(entities, id, false);    // before the burst: RequestBurst creates an entity
            RequestBurst(entities, SpriteCenter(entities, id), kPickupBurst);
        }
        mTaken.clear();
        return ECSEngine::kContinue;
    }

private:
    // Hides a drop by making its sprite fully transparent
    static void SetVisible(ECSEngine::EntityManager<COMPONENTS>& entities, ECSEngine::EntityID id, bool visible) {
        if (entities.HasComponent<ECSEngine::SpriteComponent>(id)) {
            entities.GetComponent<ECSEngine::SpriteComponent>(id).tint.a = visible ? 255 : 0;
        }
    }

    // Puts every taken drop back
    static void RestoreAll(ECSEngine::EntityManager<COMPONENTS>& entities) {
        auto& pickups = entities.GetComponentStorage<PickupComponent>();
        for (std::size_t i = 0; i < pickups.mStorage.size(); ++i) {
            if (pickups.mValid[i] && pickups.mStorage[i].taken) {
                pickups.mStorage[i].taken = false;
                SetVisible(entities, pickups.mOwner[i], true);
            }
        }
    }

    std::vector<ECSEngine::EntityID> mTaken;    // kept between frames to reuse memory
    int mDeaths = 0;                            // the player's respawn count last frame

};