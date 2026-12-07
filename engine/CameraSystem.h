#pragma once

#include <algorithm>
#include <cmath>

#include "CameraComponent.h"
#include "CameraFollowerComponent.h"
#include "CameraShakeComponent.h"
#include "CollisionComponent.h"
#include "EntityManager.h"
#include "LocationComponent.h"
#include "MathUtil.h"
#include "Scene.h"
#include "SystemManager.h"

namespace ECSEngine {

// Constants
const float kCameraSnapDistance = 1.0f;
const float kShakeDecay = 0.7f; // each frame the shake keeps 70% of its size

// Computes the updated camera coordinates along a single axis so the target stays inside
inline float FollowAxis(float cameraPos, float target, float windowSize,
                 float softMin, float softMax, float hardMin, float hardMax,
                 float scale, float speed) {

    const float screenPos{(target - cameraPos) / scale + windowSize / 2};

    // How far in pixels the target is past the soft zone, 0 while inside it
    float outside{0};
    if (screenPos < softMin) {
        outside = screenPos - softMin;
    } else if (screenPos > softMax) {
        outside = screenPos - softMax;
    }

    float move{(std::abs(outside) < kCameraSnapDistance) ? outside : outside * speed};

    // Moving the camera in +direction moves the target on screen in -direction
    move = std::clamp(move, screenPos - hardMax, screenPos - hardMin);
    return cameraPos + move * scale;
}

// Moves the camera along x to follow the CameraFollower's entity (y stays fixed).
//   - Outside softExclusion the camera eases toward the target at camera.speed.
//   - The target can never leave hardExclusion; there the camera follows it directly.
//   - Shake is added for this frame only, so it never moves the real camera.
template <typename... Components>
class CameraSystem : public System<Components...> {
public:
    const std::string& GetName() const override {
        static std::string name = "CameraSystem";
        return name;
    }

    tSystemReturn Run(EngineView<Components...>* /*engine*/, SceneView<Components...>* scene) override {
        auto& entities = scene->GetEntityManager();
        auto& window = scene->GetWindowManager();
        auto& cameras = entities.template GetComponentStorage<CameraComponent>();
        const CameraFollower* follower = FindFirst<CameraFollower>(entities);

        for (size_t i = 0; i < cameras.mStorage.size(); ++i) {
            if (!cameras.mValid[i]) {
                continue;
            }

            CameraComponent& camera = cameras.mStorage[i];
            if (follower && entities.template HasComponent<LocationComponent>(follower->entityID)) {
                // Follow axis for x-axis always
                const Rect windowBounds{window.GetWindowBounds()};

                const float softLeft {camera.softExclusion.topLeft.x};
                const float softRight{softLeft + camera.softExclusion.width};
                const float hardLeft {camera.hardExclusion.topLeft.x};
                const float hardRight{hardLeft + camera.hardExclusion.width};
                camera.position.x = FollowAxis(
                    camera.position.x, TargetX(entities, follower->entityID), windowBounds.width,
                    softLeft, softRight, hardLeft, hardRight,
                    camera.worldUnitsPerPixel, camera.speed
                );

                // Follow axis for y-axis if set
                if (camera.followY) {
                    const float softTop{camera.softExclusionY.topLeft.y};
                    const float softBottom{softTop + camera.softExclusionY.height};
                    const float hardTop{camera.hardExclusionY.topLeft.y};
                    const float hardBottom{hardTop + camera.hardExclusionY.height};
                    camera.position.y = FollowAxis(
                        camera.position.y, TargetY(entities, follower->entityID), windowBounds.height,
                        softTop, softBottom, hardTop, hardBottom,
                        camera.worldUnitsPerPixel, camera.speed
                    );
                }
            }

            Point2D center = camera.position;
            const EntityID owner = cameras.mOwner[i];
            if (entities.template HasComponent<CameraShake>(owner)) {
                CameraShake& shake = entities.template GetComponent<CameraShake>(owner);

                if (shake.frameLimit > 0) {
                    // Flip side every frame and shrink, so the view rattles and then settles
                    const float side = (shake.frameLimit % 2 == 0) ? 1.0f : -1.0f;

                    center.x += side * shake.offset.x * camera.worldUnitsPerPixel;
                    center.y += side * shake.offset.y * camera.worldUnitsPerPixel;
                    shake.offset = kShakeDecay * shake.offset;

                    --shake.frameLimit;
                }
            }

            window.SetWorldScale(camera.worldUnitsPerPixel);
            window.SetWorldCenter(center);
            return kContinue;   // only one camera can drive the window
        }
        return kContinue; 
    }

private:

    // World x the camera follows: the middle of the collision box, or the location if there is none
    static float TargetX(EntityManager<Components...>& entities, EntityID id) {
        float x = entities.template GetComponent<LocationComponent>(id).loc.x;

        if (entities.template HasComponent<CollisionComponent>(id)) {
            const Rect& box = entities.template GetComponent<CollisionComponent>(id).collisionBox;
            x += box.topLeft.x + box.width / 2;
        }

        return x;
    }

    // World y the camera follows (the middle of the collision box, or the location if there is none)
    static float TargetY(EntityManager<Components...>& entities, EntityID id) {
        float y{entities.template GetComponent<LocationComponent>(id).loc.y};

        if (entities.template HasComponent<CollisionComponent>(id)) {
            const Rect& box{entities.template GetComponent<CollisionComponent>(id).collisionBox};
            y += box.topLeft.y + box.height / 2;
        }

        return y;
    }

    // Returns the first valid T, or nullptr if there is none
    template <typename T>
    static T* FindFirst(EntityManager<Components...>& entities) {
        auto& storage = entities.template GetComponentStorage<T>();

        for (size_t i = 0; i < storage.mStorage.size(); ++i) {
            if (storage.mValid[i]) {
                return &storage.mStorage[i];
            }
        }

        return nullptr;
    }

};

}  // namespace ECSEngine
