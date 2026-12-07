#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

#include "../Game.h"
#include "../Interact.h"
#include "../Particles.h"
#include "../Lighting.h"
#include "CameraShakeComponent.h"
#include "LightSystem.h"
#include "MovementComponent.h"
#include "SystemManager.h"

// Shadow creatures: drift toward the player through rock (slower in light), burn
// away the longer they are lit, and steal oil on touch. Writes each shadow's
// intactness into its tint's alpha for dissolve.frag
class ShadowSystem : public ECSEngine::System<COMPONENTS> {
public:
    const std::string& GetName() const override {
        static const std::string name("ShadowSystem");
        return name;
    }

    ECSEngine::tSystemReturn Run(EngineViewT* engine, Scene* scene) override {
        auto& entities = scene->GetEntityManager();
        CollectLights(entities, mLights);
        const auto player = FindPlayer(entities);
        const ECSEngine::Rect playerBox = player ? PlayerBox(entities, *player) : ECSEngine::Rect{};
        const ECSEngine::Point2D target = Center(playerBox);

        float damage = 0.0f;
        float pushSide = 1.0f;  // which way a hit knocks the player
        auto& shadows = entities.GetComponentStorage<ShadowComponent>();
        for (std::size_t i = 0; i < shadows.mStorage.size(); ++i) {
            const ECSEngine::EntityID id = shadows.mOwner[i];
            if (!shadows.mValid[i] || !entities.HasComponent<ECSEngine::LocationComponent>(id) ||
                !entities.HasComponent<ECSEngine::SpriteComponent>(id)) {
                continue;
            }
            ShadowComponent& shadow = shadows.mStorage[i];
            ECSEngine::Point2D& loc = entities.GetComponent<ECSEngine::LocationComponent>(id).loc;
            ECSEngine::SpriteComponent& sprite = entities.GetComponent<ECSEngine::SpriteComponent>(id);
            const ECSEngine::Rect box = WorldBox(sprite.bounds, loc);
            const ECSEngine::Point2D center = Center(box);

            const float light = LightIntensityAt(center, mLights);
            UpdateDissolve(shadow, light);
            if (IsDissolved(shadow)) {
                mGone.push_back(id);
                continue;
            }
            sprite.tint.a = static_cast<std::uint8_t>(255.0f * (1.0f - shadow.dissolve));
            if (shadow.hitCooldown > 0) {
                --shadow.hitCooldown;
            }
            if (!player) {
                continue;
            }

            // Drift toward the player, slower the more light it is in
            const float dx = target.x - center.x;
            const float dy = target.y - center.y;
            const float distance = std::sqrt(dx * dx + dy * dy);
            if (distance > 1.0f && distance < shadow.aggroRadius) {
                const float step = shadow.speed * (1.0f - kLightSlow * light);
                loc.x += dx / distance * step;
                loc.y += dy / distance * step;
            }

            if (shadow.hitCooldown == 0 && Overlaps(box, playerBox)) {
                shadow.hitCooldown = kHitCooldown;
                damage += shadow.oilDamage;
                pushSide = dx >= 0.0f ? 1.0f : -1.0f;
            }
        }

        if (damage > 0.0f) {
            Hurt(engine, entities, *player, damage, pushSide);
            mFlashFrames = kFlashFrames;
        }
        if (player && entities.HasComponent<ECSEngine::SpriteComponent>(*player)) {
            entities.GetComponent<ECSEngine::SpriteComponent>(*player).tint =
                mFlashFrames > 0 ? kHurtTint : sf::Color::White;
        }
        if (mFlashFrames > 0) {
            --mFlashFrames;
        }
        if (damage > 0.0f) {
            RequestBurst(entities, target, kAshBurst);  // creates an entity: after the references above
        }
        // Removed after the loop so no slot disappears while it is being checked
        for (ECSEngine::EntityID id : mGone) {
            RequestBurst(entities, SpriteCenter(entities, id), kAshBurst);
            entities.RemoveEntity(id);
        }
        mGone.clear();
        return ECSEngine::kContinue;
    }

private:
    static constexpr int kHitCooldown = 60;
    static constexpr float kLightSlow = 0.6f;   // at a light's centre a shadow still moves at 40% speed
    static constexpr int kFlashFrames = 20;
    inline static const sf::Color kHurtTint{255, 80, 80};
    static constexpr float kKnockbackX = 14.0f;
    static constexpr float kKnockbackY = 18.0f;
    static constexpr int kShakeFrames = 10;
    static constexpr float kShakePixels = 12.0f;

    static ECSEngine::Point2D Center(const ECSEngine::Rect& r) {
        return {r.topLeft.x + r.width / 2.0f, r.topLeft.y + r.height / 2.0f};
    }

    // Takes oil, knocks the player away from the shadow and shakes the camera once
    static void Hurt(EngineViewT* engine, ECSEngine::EntityManager<COMPONENTS>& entities,
                     ECSEngine::EntityID player, float damage, float pushSide) {
        LanternComponent& lantern = entities.GetComponent<LanternComponent>(player);
        lantern.oil = std::max(0.0f, lantern.oil - damage);  // 0 makes LanternSystem respawn the player

        if (entities.HasComponent<ECSEngine::MovementComponent>(player)) {
            entities.GetComponent<ECSEngine::MovementComponent>(player).velocity = {pushSide * kKnockbackX, -kKnockbackY};
        }
        if (const auto camera = FindFirstOwner<ECSEngine::CameraShake>(entities)) {
            ECSEngine::CameraShake& shake = entities.GetComponent<ECSEngine::CameraShake>(*camera);
            shake.frameLimit = kShakeFrames;
            shake.offset = {kShakePixels, kShakePixels * 0.5f};
        }
        engine->GetSoundManager().GetSound("hurt").play();
    }

    std::vector<LightSample> mLights;       // kept between frames to reuse memory
    std::vector<ECSEngine::EntityID> mGone;
    int mFlashFrames = 0;                   // frames the player stays red after a hit
};