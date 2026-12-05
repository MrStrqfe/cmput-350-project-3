#pragma once

#include <utility>

#include "../Game.h"
#include "../Interact.h"
#include "../Particles.h"
#include "../Scenes.h"
#include "ScoreComponent.h"
#include "SystemManager.h"

// The Great Beacon. Counts the frames played (not while paused, since only the top
// scene updates). Pressing E at the beacon lights it, and 2 s later the gameplay
// scene is swapped for the victory screen
class GoalSystem : public ECSEngine::System<COMPONENTS> {
public:
    // flame is the animation the beacon plays once lit
    explicit GoalSystem(AnimationComponent flame) : mFlame(std::move(flame)) {}

    const std::string& GetName() const override {
        static const std::string name("GoalSystem");
        return name;
    }

    ECSEngine::tSystemReturn Run(EngineViewT* engine, Scene* scene) override {
        ++mFramesPlayed;
        auto& entities = scene->GetEntityManager();
        const auto beacon = FindFirstOwner<GoalComponent>(entities);
        if (!beacon) {
            return ECSEngine::kContinue;
        }
        GoalComponent& goal = entities.GetComponent<GoalComponent>(*beacon);

        if (goal.framesSinceLit >= 0) {
            if (++goal.framesSinceLit == kFramesToWin) {
                const auto score = FindFirstOwner<ECSEngine::ScoreComponent>(entities);
                const int braziersLit = score ? entities.GetComponent<ECSEngine::ScoreComponent>(*score).score : 0;
                engine->PopScene();     // this scene; the engine keeps it alive until the frame ends
                engine->AddScene(MakeVictoryScene(*engine, mFramesPlayed, braziersLit));
            }
            return ECSEngine::kContinue;
        }

        const auto player = FindPlayer(entities);
        if (player && PressedInteract(entities, *player) &&
            SpriteOverlaps(entities, *beacon, PlayerBox(entities, *player))) {
            goal.framesSinceLit = 0;    // set before AddComponent, which may move components
            entities.AddComponent(*beacon, LightComponent{kLightRadius, kFlicker});
            entities.AddComponent(*beacon, mFlame);
            engine->GetSoundManager().GetSound("star").play();
            RequestBurst(entities, SpriteCenter(entities, *beacon), kBeaconBurst);
        }
        return ECSEngine::kContinue;
    }

private:
    static constexpr int kFramesToWin = 2 * static_cast<int>(ECSEngine::kFramesPerSecond);
    static constexpr float kLightRadius = 420.0f;
    static constexpr float kFlicker = 0.04f;

    AnimationComponent mFlame;
    int mFramesPlayed = 0;
};