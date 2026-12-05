#pragma once

#include <optional>
#include <utility>

#include "../Game.h"
#include "../Interact.h"
#include "../Particles.h"
#include "RespawnComponent.h"
#include "ScoreComponent.h"
#include "SystemManager.h"

// Braziers: pressing E while touching an unlit one lights it. It starts to glow
// and flicker, becomes the player's respawn point, refills the lantern and adds 1 to the score
class BrazierSystem : public ECSEngine::System<COMPONENTS> {
public:
    // flame is the animation a brazier plays once lit
    explicit BrazierSystem(AnimationComponent flame) : mFlame(std::move(flame)) {}

    const std::string& GetName() const override {
        static const std::string name("BrazierSystem");
        return name;
    }

    ECSEngine::tSystemReturn Run(EngineViewT* engine, Scene* scene) override {
        auto& entities = scene->GetEntityManager();
        const auto player = FindPlayer(entities);
        if (!player || !PressedInteract(entities, *player)) {
            return ECSEngine::kContinue;
        }
        const ECSEngine::Rect playerBox = PlayerBox(entities, *player);

        std::optional<ECSEngine::EntityID> lit;
        auto& braziers = entities.GetComponentStorage<BrazierComponent>();
        for (std::size_t i = 0; i < braziers.mStorage.size() && !lit; ++i) {
            const ECSEngine::EntityID id = braziers.mOwner[i];
            if (braziers.mValid[i] &&
                TryLightBrazier(braziers.mStorage[i], true, SpriteOverlaps(entities, id, playerBox))) {
                lit = id;
            }
        }
        if (lit) {
            Light(engine, entities, *lit, *player);
        }
        return ECSEngine::kContinue;
    }

private:
    static constexpr float kLightRadius = 220.0f;
    static constexpr float kFlicker = 0.05f;

    void Light(EngineViewT* engine, ECSEngine::EntityManager<COMPONENTS>& entities,
               ECSEngine::EntityID brazier, ECSEngine::EntityID player) {
        entities.AddComponent(brazier, LightComponent{kLightRadius, kFlicker});
        entities.AddComponent(brazier, mFlame);     // AnimationSystem now swaps its sprite

        // The player comes back standing on the brazier's floor, centred on it
        if (entities.HasComponent<ECSEngine::RespawnComponent>(player) &&
            entities.HasComponent<ECSEngine::SpriteComponent>(player)) {
            const ECSEngine::Rect box = WorldBox(entities.GetComponent<ECSEngine::SpriteComponent>(brazier).bounds,
                                                 entities.GetComponent<ECSEngine::LocationComponent>(brazier).loc);
            const ECSEngine::Rect& body = entities.GetComponent<ECSEngine::SpriteComponent>(player).bounds;
            entities.GetComponent<ECSEngine::RespawnComponent>(player).loc =
                {box.topLeft.x + (box.width - body.width) / 2.0f, box.topLeft.y + box.height - body.height};
        }

        LanternComponent& lantern = entities.GetComponent<LanternComponent>(player);
        lantern.oil = lantern.maxOil;

        if (const auto score = FindFirstOwner<ECSEngine::ScoreComponent>(entities)) {
            ++entities.GetComponent<ECSEngine::ScoreComponent>(*score).score;
        }
        engine->GetSoundManager().GetSound("star").play();
        RequestBurst(entities, SpriteCenter(entities, brazier), kIgniteBurst);
    }

    AnimationComponent mFlame;
};