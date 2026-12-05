#pragma once

#include <optional>

#include "CollisionComponent.h"
#include "Game.h"
#include "InputComponent.h"
#include "LocationComponent.h"
#include "SpriteComponent.h"

// Overlap tests for things the player touches or uses (oil drops, braziers, the beacon)
// They have no CollisionComponent, so CollisionSystem leaves them alone

// A box relative to an entity, moved into world space
inline ECSEngine::Rect WorldBox(const ECSEngine::Rect& box, ECSEngine::Point2D loc) {
    return {{loc.x + box.topLeft.x, loc.y + box.topLeft.y}, box.width, box.height};
}

// True if the boxes overlap. Touching edges do not count
inline bool Overlaps(const ECSEngine::Rect& a, const ECSEngine::Rect& b) {
    return a.topLeft.x < b.topLeft.x + b.width && b.topLeft.x < a.topLeft.x + a.width &&
    a.topLeft.y < b.topLeft.y + b.height && b.topLeft.y < a.topLeft.y + a.height;
}

// The owner of the first valid T in the scene, or nothing if there is none
template <typename T>
std::optional<ECSEngine::EntityID>
FindFirstOwner(ECSEngine::EntityManager<COMPONENTS>& entities) {
    auto& storage = entities.GetComponentStorage<T>();
    for (std::size_t i = 0; i < storage.mStorage.size(); ++i) {
        if (storage.mValid[i]) {
            return storage.mOwner[i];
        }
    }
    return std::nullopt;
}

// The player is the entity with a lantern, a location and a collision box
inline std::optional<ECSEngine::EntityID>
FindPlayer(ECSEngine::EntityManager<COMPONENTS>& entities) {
    const auto id = FindFirstOwner<LanternComponent>(entities);
    if (!id || !entities.HasComponent<ECSEngine::LocationComponent>(*id) ||
        !entities.HasComponent<ECSEngine::CollisionComponent>(*id)) {
        return std::nullopt;
    }
    return id;
}

// The player's collision box in world space, player must come from FindPlayer
inline ECSEngine::Rect PlayerBox(ECSEngine::EntityManager<COMPONENTS>& entities, ECSEngine::EntityID player) {
    return WorldBox(entities.GetComponent<ECSEngine::CollisionComponent>(player).collisionBox,
            entities.GetComponent<ECSEngine::LocationComponent>(player).loc);
}

// True if the entity's sprite overlaps box. False if it has no sprite or location
inline bool SpriteOverlaps(ECSEngine::EntityManager<COMPONENTS>& entities, ECSEngine::EntityID id, const ECSEngine::Rect& box) {
    if (!entities.HasComponent<ECSEngine::SpriteComponent>(id) || !entities.HasComponent<ECSEngine::LocationComponent>(id)) {
        return false;
    }
    return Overlaps(WorldBox(entities.GetComponent<ECSEngine::SpriteComponent>(id).bounds,
        entities.GetComponent<ECSEngine::LocationComponent>(id).loc), box);
}

// Centre of the entity's sprite in world space. It must have a sprite and a location
inline ECSEngine::Point2D SpriteCenter(ECSEngine::EntityManager<COMPONENTS>& entities, ECSEngine::EntityID id) {
    const ECSEngine::Rect box = WorldBox(entities.GetComponent<ECSEngine::SpriteComponent>(id).bounds,
                                         entities.GetComponent<ECSEngine::LocationComponent>(id).loc);
    return {box.topLeft.x + box.width / 2.0f, box.topLeft.y + box.height / 2.0f};
}

// True on the frame the player presses the interact key (E)
inline bool PressedInteract(ECSEngine::EntityManager<COMPONENTS>& entities, ECSEngine::EntityID player) {
    return entities.HasComponent<ECSEngine::InputComponent>(player) && JustPressed(entities.GetComponent<ECSEngine::InputComponent>(player), kKeyInteract);
}

// Lights the brazier if interact was pressed while touching it
// Returns true only on the call that lights it
inline bool TryLightBrazier(BrazierComponent& brazier, bool interactPressed, bool overlapping) {
    if (brazier.lit || !interactPressed || !overlapping) {
        return false;
    }
    brazier.lit = true;
    return true;
}