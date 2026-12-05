#pragma once

#include <algorithm>
#include <vector>

#include "../Game.h"
#include "../Interact.h"
#include "../Particles.h"
#include "SystemManager.h"

// Oil drops: touching one adds its oil to the lantern (up to full) and removes it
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
        const ECSEngine::Rect playerBox = PlayerBox(entities, *player);

        float oilGained = 0.0f;
        auto& pickups = entities.GetComponentStorage<PickupComponent>();
        for (std::size_t i = 0; i < pickups.mStorage.size(); ++i) {
            if (pickups.mValid[i] && SpriteOverlaps(entities, pickups.mOwner[i], playerBox)) {
                oilGained += pickups.mStorage[i].oil;
                mTaken.push_back(pickups.mOwner[i]);
            }
        }
        if (mTaken.empty()) {
            return ECSEngine::kContinue;
        }

        LanternComponent& lantern = entities.GetComponent<LanternComponent>(*player);
        lantern.oil = std::min(lantern.maxOil, lantern.oil + oilGained);
        engine->GetSoundManager().GetSound("star").play();


        // Removed after the loop so no slot disappears while it is being checked
        for (ECSEngine::EntityID id : mTaken) {
            RequestBurst(entities, SpriteCenter(entities, id), kPickupBurst);
            entities.RemoveEntity(id);
        }
        mTaken.clear();
        return ECSEngine::kContinue;
    }

private:
    std::vector<ECSEngine::EntityID> mTaken;    // kept between frames to reuse memory

};