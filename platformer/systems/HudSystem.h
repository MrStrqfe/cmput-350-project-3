#pragma once

#include "../Game.h"
#include "../Interact.h"
#include "SpriteComponent.h"
#include "SystemManager.h"

#include <algorithm>

// The oil bar in the top-left: its fill shrinks with the lantern's oil and turns red when low
class HudSystem : public ECSEngine::System<COMPONENTS> {
public:
    static constexpr float kBarWidth = 200.0f;    // window pixels when the tank is full
    static constexpr float kBarHeight = 16.0f;

    explicit HudSystem(ECSEngine::EntityID fill) : mFill(fill) {}

    const std::string& GetName() const override {
        static const std::string name("HudSystem");
        return name;
    }

    ECSEngine::tSystemReturn Run(EngineViewT*, Scene* scene) override {
        auto& entities = scene->GetEntityManager();
        const auto owner = FindFirstOwner<LanternComponent>(entities);
        if (!owner || !entities.HasComponent<ECSEngine::SpriteComponent>(mFill)) {
            return ECSEngine::kContinue;
        }

        const LanternComponent& lantern = entities.GetComponent<LanternComponent>(*owner);
        const float left = std::clamp(lantern.oil / lantern.maxOil, 0.0f, 1.0f);

        ECSEngine::SpriteComponent& fill = entities.GetComponent<ECSEngine::SpriteComponent>(mFill);
        fill.bounds.width = kBarWidth * left;
        fill.tint = left < kLowOil ? kLowColor : kFullColor;
        return ECSEngine::kContinue;
    }

private:
    static constexpr float kLowOil = 0.25f;                 // below this the bar turns red
    inline static const sf::Color kFullColor{255, 170, 60}; // warm orange
    inline static const sf::Color kLowColor{220, 40, 30};   // red

    ECSEngine::EntityID mFill;  // the bar sprite that shrinks
};