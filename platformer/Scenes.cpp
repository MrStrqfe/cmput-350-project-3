#include "Scenes.h"

#include <algorithm>
#include <array>
#include <memory>
#include <random>
#include <string>

#include "CameraSystem.h"
#include "CollisionLateSystem.h"
#include "CollisionSystem.h"
#include "Game.h"
#include "GravitySystem.h"
#include "InputSystem.h"
#include "LevelLoader.h"
#include "MovementSystem.h"
#include "ScoreSystem.h"
#include "SpawnSystem.h"
#include "SpriteSystem.h"
#include "components/BrazierComponent.h"
#include "components/GoalComponent.h"
#include "systems/MenuSystem.h"
#include "systems/PauseSystem.h"
#include "systems/VictorySystem.h"
#include "systems/AnimationSystem.h"
#include "systems/LanternSystem.h"
#include "systems/LightSystem.h"
#include "systems/BrazierSystem.h"
#include "systems/GoalSystem.h"
#include "systems/PickupSystem.h"
#include "systems/ShadowSystem.h"
#include "systems/ParticleSystem.h"
#include "systems/MothSystem.h"

// Builds the four scenes. Menu screens use a fixed kUiWidth x kUiHeight view,
// so they scale with the window (bonus 2); gameplay uses the camera.

namespace {

// The UI images in assets/ui/, each used whole.
const ECSEngine::Rect kWhiteSource{{0.f, 0.f}, 4.f, 4.f};
const ECSEngine::Rect kTitleSource{{0.f, 0.f}, 800.f, 140.f};
const ECSEngine::Rect kPromptsSource{{0.f, 0.f}, 600.f, 100.f};
const ECSEngine::Rect kPausedSource{{0.f, 0.f}, 600.f, 160.f};
const ECSEngine::Rect kVictorySource{{0.f, 0.f}, 640.f, 330.f};

// Where victory.png leaves room for its two numbers (relative to the image).
const float kVictoryDigitsX = 420.f;
const float kVictoryTimeY = 126.f;
const float kVictoryBraziersY = 196.f;

const float kDigitSize = 48.f;
const float kDigitStep = 40.f;  // the digit images have empty sides, so they overlap a little

const sf::Color kMenuBackdrop{16, 14, 24};
const sf::Color kPauseBackdrop{0, 0, 0, 160};  // see-through, so the frozen game shows

// An entity with only a location and a sprite.
ECSEngine::EntityID AddSprite(Scene& scene, ECSEngine::SpriteID sprite, ECSEngine::Point2D at,
                              float width, float height, int layer, bool worldSpace = true) {
    auto& entities = scene.GetEntityManager();
    const ECSEngine::EntityID id = entities.CreateEntity("sprite");
    entities.AddComponent(id, ECSEngine::LocationComponent{at});
    entities.AddComponent(
        id, ECSEngine::SpriteComponent{sprite, {{0.f, 0.f}, width, height}, worldSpace, layer});
    return id;
}

// A whole UI image, centred left to right, with its top at `top`.
void AddCenteredImage(EngineViewT& engine, Scene& scene, const std::string& file,
                      const ECSEngine::Rect& source, float top) {
    const ECSEngine::SpriteID sprite =
        engine.GetSpriteManager().RegisterTexture(gResourcePath + file, source);
    AddSprite(scene, sprite, {(kUiWidth - source.width) / 2.f, top}, source.width,
              source.height, kLayerWorld);
}

// The digit sprites 0-9. They are stacked 9 (top) to 0 (bottom) in one column of the tile sheet.
std::array<ECSEngine::SpriteID, 10> RegisterDigits(ECSEngine::SpriteManager& sprites) {
    std::array<ECSEngine::SpriteID, 10> digits{};
    for (int d = 0; d < 10; ++d) {
        digits[d] = sprites.RegisterTexture(gResourcePath + "spritesheet-tiles-default.png",
                                            {{832.f, 832.f - 64.f * d}, 64.f, 64.f});
    }
    return digits;
}

// Shows `value` as `count` digits (with leading zeros) starting at `topLeft`.
void AddNumber(Scene& scene, const std::array<ECSEngine::SpriteID, 10>& digits, int value,
               int count, ECSEngine::Point2D topLeft) {
    int largest = 1;
    for (int i = 0; i < count; ++i) {
        largest *= 10;
    }
    value = std::clamp(value, 0, largest - 1);
    for (int i = count - 1; i >= 0; --i) {  // ones digit first, on the right
        AddSprite(scene, digits[value % 10], {topLeft.x + kDigitStep * i, topLeft.y}, kDigitSize,
                  kDigitSize, kLayerWorld);
        value /= 10;
    }
}

// A menu-style scene: fixed UI view, a colour behind everything, and a keyboard entity.
std::shared_ptr<Scene> MakeUiScene(EngineViewT& engine, sf::Color backdrop) {
    std::shared_ptr<Scene> scene = engine.MakeScene();
    scene->GetWindowManager().SetLogicalSize(kUiWidth, kUiHeight);

    // In window pixels and far bigger than any window, so it also covers the letterbox bars.
    const ECSEngine::SpriteID white =
        engine.GetSpriteManager().RegisterTexture(gResourcePath + "ui/white.png", kWhiteSource);
    const ECSEngine::EntityID back =
        AddSprite(*scene, white, {0.f, 0.f}, 10000.f, 10000.f, kLayerBackdrop, false);
    scene->GetEntityManager().GetComponent<ECSEngine::SpriteComponent>(back).tint = backdrop;

    auto& entities = scene->GetEntityManager();
    const ECSEngine::EntityID keyboard = entities.CreateEntity("keyboard");
    entities.AddComponent(keyboard, ECSEngine::InputComponent{keyboard});
    return scene;
}

// The yellow character's clips. Its frames are in column 0 of the characters sheet, 128 px apart.
AnimationComponent MakePlayerAnimation(ECSEngine::SpriteManager& sprites) {
    auto frame = [&](float row) {
        return sprites.RegisterTexture(gResourcePath + "spritesheet-characters-default.png", {{0.0f, 128.0f * row}, 128.0f, 128.0f});
    };
    AnimationComponent anim;
    anim.clips[kAnimIdle] = {frame(5)};
    anim.clips[kAnimWalk] = {frame(2), frame(3)};
    anim.clips[kAnimJump] = {frame(1)};
    anim.clips[kAnimFall] = {frame(0)};
    return anim;
}

const std::string kTileSheet = "spritesheet-tiles-default.png";
const ECSEngine::Rect kTorchOffSource{{0.0f, 512.0f}, 64.0f, 64.0f};
const ECSEngine::Rect kOilSource{{896.0f, 320.0f}, 64.0f, 64.0f};

// A lit torch's flicker: the two burning torch frames
AnimationComponent MakeFlameAnimation(ECSEngine::SpriteManager& sprites) {
    auto frame = [&](float row) {
        return sprites.RegisterTexture(gResourcePath + kTileSheet, {{0.0f, 64.0f * row}, 64.0f, 64.0f});
    };
    AnimationComponent anim;
    anim.clips[kAnimIdle] = {frame(6), frame(7)};
    anim.ticksPerFrame = 10;
    return anim;
}

// An oil drop, drawn through the lighting shader so you only see it near light
void AddOilDrop(EngineViewT& engine, Scene& scene, ECSEngine::Point2D at, sf::Shader* lighting) {
    const ECSEngine::SpriteID sprite = engine.GetSpriteManager().RegisterTexture(gResourcePath + kTileSheet, kOilSource);
    const ECSEngine::EntityID id = AddSprite(scene, sprite, at, 48.0f, 48.0f, kLayerWorld);
    scene.GetEntityManager().GetComponent<ECSEngine::SpriteComponent>(id).shader = lighting;
    scene.GetEntityManager().AddComponent(id, PickupComponent());
}

// An unlit torch of the given size. Not shaded, so it can be seen in the dark
ECSEngine::EntityID AddTorch(EngineViewT& engine, Scene& scene, ECSEngine::Point2D at, float size) {
    const ECSEngine::SpriteID sprite = engine.GetSpriteManager().RegisterTexture(gResourcePath + kTileSheet, kTorchOffSource);
    return AddSprite(scene, sprite, at, size, size, kLayerWorld);
}

const std::string kEnemySheet = "spritesheet-enemies-default.png";

// The purple floater in column 6 of the enemy sheet, bobbing through its 3 frames
AnimationComponent MakeShadowAnimation(ECSEngine::SpriteManager& sprites) {
    auto frame = [&](float row) {
        return sprites.RegisterTexture(gResourcePath + kEnemySheet, {{384.0f, 64.0f * row}, 64.0f, 64.0f});
    };
    AnimationComponent anim;
    anim.clips[kAnimIdle] = {frame(0), frame(1), frame(2), frame(1)};
    anim.ticksPerFrame = 12;
    return anim;
}

// A shadow creature, drawn with the dissolve shader
void AddShadow(EngineViewT& engine, Scene& scene, ECSEngine::Point2D at, sf::Shader* dissolve) {
    const AnimationComponent anim = MakeShadowAnimation(engine.GetSpriteManager());
    const ECSEngine::EntityID id = AddSprite(scene, anim.clips[kAnimIdle][0], at, 64.0f, 64.0f, kLayerWorld);
    auto& entities = scene.GetEntityManager();
    entities.GetComponent<ECSEngine::SpriteComponent>(id).shader = dissolve;
    entities.AddComponent(id, anim);
    entities.AddComponent(id, ShadowComponent{});
}

const sf::Color kMothTint{235, 225, 190};   // pale, so the black fly reads as a moth

// The fly in column 5 of the enemy sheet, flapping through its 3 frames
AnimationComponent MakeMothAnimation(ECSEngine::SpriteManager& sprites) {
    auto frame = [&](float row) {
        return sprites.RegisterTexture(gResourcePath + kEnemySheet, {{320.0f, 64.0f * row}, 64.0f, 64.0f});
    };
    AnimationComponent anim;
    anim.clips[kAnimIdle] = {frame(2), frame(3), frame(4)};
    anim.ticksPerFrame = 4;
    return anim;
}

// count moth scattered around center, flying off in random directions.
// Each starts on a random frame so they don't all flap together
void AddMothSwarm(EngineViewT& engine, Scene& scene, ECSEngine::Point2D center, int count, std::mt19937& rng) {
    const AnimationComponent anim = MakeMothAnimation(engine.GetSpriteManager());
    std::uniform_real_distribution<float> offset(-60.0f, 60.0f);
    std::uniform_real_distribution<float> speed(-2.0f, 2.0f);
    std::uniform_int_distribution<int> startFrame(0, 2);
    auto& entities = scene.GetEntityManager();
    for (int i = 0; i < count; ++i) {
        const ECSEngine::Point2D at{center.x + offset(rng), center.y + offset(rng)};
        const ECSEngine::EntityID id = AddSprite(scene, anim.clips[kAnimIdle][0], at, 24.0f, 24.0f, kLayerWorld);
        entities.GetComponent<ECSEngine::SpriteComponent>(id).tint = kMothTint;
        entities.AddComponent(id, ECSEngine::MovementComponent{{speed(rng), speed(rng)}});
        AnimationComponent flap = anim;
        flap.frame = static_cast<std::size_t>(startFrame(rng));
        entities.AddComponent(id, flap);
        entities.AddComponent(id, MothComponent{center});
    }
}

}  // namespace

std::shared_ptr<Scene> MakeMenuScene(EngineViewT& engine) {
    std::shared_ptr<Scene> scene = MakeUiScene(engine, kMenuBackdrop);
    AddCenteredImage(engine, *scene, "ui/title.png", kTitleSource, 150.f);
    AddCenteredImage(engine, *scene, "ui/prompts.png", kPromptsSource, 340.f);

    auto& systems = scene->GetSystemManager();
    systems.AddSystem(std::make_unique<MenuSystem>());
    systems.AddSystem(std::make_unique<ECSEngine::SpriteSystem<COMPONENTS>>());
    return scene;
}

std::shared_ptr<Scene> MakePauseScene(EngineViewT& engine) {
    std::shared_ptr<Scene> scene = MakeUiScene(engine, kPauseBackdrop);
    scene->SetOverlay(true);
    AddCenteredImage(engine, *scene, "ui/paused.png", kPausedSource,
                     (kUiHeight - kPausedSource.height) / 2.f);

    auto& systems = scene->GetSystemManager();
    systems.AddSystem(std::make_unique<PauseMenuSystem>());
    systems.AddSystem(std::make_unique<ECSEngine::SpriteSystem<COMPONENTS>>());
    return scene;
}

std::shared_ptr<Scene> MakeVictoryScene(EngineViewT& engine, int framesTaken, int braziersLit) {
    std::shared_ptr<Scene> scene = MakeUiScene(engine, kMenuBackdrop);
    const float left = (kUiWidth - kVictorySource.width) / 2.f;
    const float top = (kUiHeight - kVictorySource.height) / 2.f;
    AddCenteredImage(engine, *scene, "ui/victory.png", kVictorySource, top);

    const auto digits = RegisterDigits(engine.GetSpriteManager());
    const int seconds = framesTaken / static_cast<int>(ECSEngine::kFramesPerSecond);
    AddNumber(*scene, digits, seconds, 4, {left + kVictoryDigitsX, top + kVictoryTimeY});
    AddNumber(*scene, digits, braziersLit, 2, {left + kVictoryDigitsX, top + kVictoryBraziersY});

    auto& systems = scene->GetSystemManager();
    systems.AddSystem(std::make_unique<VictorySystem>());
    systems.AddSystem(std::make_unique<ECSEngine::SpriteSystem<COMPONENTS>>());
    return scene;
}

// For now this is the Project 2 level, so the scene flow can be tried out.
std::shared_ptr<Scene> MakeGameplayScene(EngineViewT& engine) {
    std::shared_ptr<Scene> scene = engine.MakeScene();
    auto& entities = scene->GetEntityManager();
    auto& sprites = engine.GetSpriteManager();

    // Tiles are drawn through the lighting shader, so the cave is dark except near
    // lights. The player, HUD and stars don't use it, so they stand out in the dark.
    auto& shaders = scene->GetShaderManager();
    shaders.RegisterShader(gResourcePath + "shaders/lighting.frag", "lighting");
    shaders.RegisterShader(gResourcePath + "shaders/dissolve.frag", "dissolve");
    sf::Shader* dissolve = shaders.GetShader("dissolve");
    sf::Shader* lighting = shaders.GetShader("lighting");

    // The sky goes on the far wall layer, behind the world.
    LoadMap(engine, *scene, gResourcePath, "sky.map", kLayerFarWall, "", lighting);
    LoadMap(engine, *scene, gResourcePath, "world.map", kLayerWorld, "", lighting);

    // Placed by hand until the level uses map markers
    AddOilDrop(engine, *scene, {968.0f, 584.0f}, lighting);
    entities.AddComponent(AddTorch(engine, *scene, {1408.0f, 576.0f}, 64.0f), BrazierComponent());
    entities.AddComponent(AddTorch(engine, *scene, {2048.0f, 576.0f}, 128.0f), GoalComponent());
    AddShadow(engine, *scene, {1200.0f, 540.0f}, dissolve);    // near the start, for testing
    AddShadow(engine, *scene, {1700.0f, 400.0f}, dissolve);    // inside the pillar, drifts out
    AddShadow(engine, *scene, {2200.0f, 620.0f}, dissolve);    // guarding the beacon

    // Make moths
    std::mt19937 mothRng(12);   // fixed seed, so the swarms start the same every run
    AddMothSwarm(engine, *scene, {1000.0f, 450.0f}, 50, mothRng);   // around the start
    AddMothSwarm(engine, *scene, {1440.0f, 500.0f}, 50, mothRng);   // over the brazier
    AddMothSwarm(engine, *scene, {2100.0f, 520.0f}, 50, mothRng);   // by the beacon

    // One extra star past the first wall, to test wall jumping.
    // It has no MovementComponent, so it floats in place until collected.
    const ECSEngine::EntityID bonusStar = entities.CreateEntity("star");
    const ECSEngine::SpriteID starSprite = sprites.RegisterTexture(gResourcePath + kStarSheet, kStarSource);
    entities.AddComponent(bonusStar, ECSEngine::LocationComponent{{33 * 64.0f, 2 * 64.0f}});
    entities.AddComponent(bonusStar, ECSEngine::SpriteComponent{starSprite, {{0.0f, 0.0f}, 64.0f, 64.0f}, true});
    ECSEngine::CollisionComponent bonusCollision{};
    bonusCollision.collisionBox = {{0.0f, 0.0f}, 64.0f, 64.0f};
    entities.AddComponent(bonusStar, bonusCollision);

    // Player
    const ECSEngine::Point2D kPlayerStart{832.f, 496.f};
    const AnimationComponent playerAnim = MakePlayerAnimation(sprites);
    const ECSEngine::EntityID player = entities.CreateEntity("player");
    entities.AddComponent(player, ECSEngine::LocationComponent{kPlayerStart});
    entities.AddComponent(player, ECSEngine::MovementComponent{});
    entities.AddComponent(player, ECSEngine::GravityComponent{{0.0f, 2.0f}});
    entities.AddComponent(player, ECSEngine::InputComponent{player});
    entities.AddComponent(player, ECSEngine::RespawnComponent{kPlayerStart});
    entities.AddComponent(player, ECSEngine::SpriteComponent{playerAnim.clips[kAnimIdle][0], {{0.0f, 0.0f}, 80.0f, 80.0f}, true});
    entities.AddComponent(player, playerAnim);
    entities.AddComponent(player, LanternComponent{});
    entities.AddComponent(player, LightComponent{260.0f, 0.03f});
    ECSEngine::CollisionComponent playerCollision{};
    playerCollision.collisionBox = {{15.0f, 18.0f}, 50.0f, 62.0f};
    playerCollision.previousCollisionBox = playerCollision.collisionBox;
    entities.AddComponent(player, playerCollision);
    entities.AddComponent(player, ECSEngine::CameraFollower{player});

    // Score: three digits in the top-left corner, in window pixels
    ECSEngine::ScoreComponent score{};
    const auto digits = RegisterDigits(sprites);
    std::copy(digits.begin(), digits.end(), score.digitTextureID);
    for (int i = 0; i < 3; ++i) {
        const ECSEngine::EntityID digit = entities.CreateEntity("score digit");
        entities.AddComponent(digit, ECSEngine::LocationComponent{{16.f + 40.f * i, 16.f}});
        entities.AddComponent(digit, ECSEngine::SpriteComponent{digits[0], {{0.f, 0.f}, 48.f, 48.f}, false, kLayerHud});
        score.digitID[i] = digit;
    }
    const ECSEngine::EntityID scoreEntity = entities.CreateEntity("score");
    entities.AddComponent(scoreEntity, score);

    // Camera
    const float kWorldHeight = 14 * 64.0f;
    const float w = static_cast<float>(kWindowWidth);
    const float h = static_cast<float>(kWindowHeight);

    ECSEngine::CameraComponent camera{};
    camera.position = {kPlayerStart.x, kWorldHeight / 2};
    camera.worldUnitsPerPixel = kWorldHeight / h;
    camera.hardExclusion = {{0.1f * w, 0.0f}, 0.8f * w, h};
    camera.softExclusion = {{0.3f * w, 0.0f}, 0.4f * w, h};
    camera.speed = 0.05f;
    // We want y to be followed for the player
    camera.followY = true;
    camera.hardExclusionY = {{0.0f, 0.1f * h}, w, 0.8f * h};
    camera.softExclusionY = {{0.0f, 0.3f * h}, w, 0.4f * h};

    const ECSEngine::EntityID cameraEntity = entities.CreateEntity("camera");
    entities.AddComponent(cameraEntity, camera);
    entities.AddComponent(cameraEntity, ECSEngine::CameraShake{0, {0.0f, 0.0f}});
    scene->GetWindowManager().SetWorldScale(camera.worldUnitsPerPixel);
    scene->GetWindowManager().SetWorldCenter(camera.position);

    // Systems. PauseSystem goes first so Esc is seen before anything moves.
    auto& systems = scene->GetSystemManager();
    systems.AddSystem(std::make_unique<PauseSystem>());
    systems.AddSystem(std::make_unique<ECSEngine::CollisionLateSystem<COMPONENTS>>());
    systems.AddSystem(std::make_unique<ECSEngine::InputSystem<COMPONENTS>>());
    systems.AddSystem(std::make_unique<ECSEngine::GravitySystem<COMPONENTS>>());
    systems.AddSystem(std::make_unique<ECSEngine::MovementSystem<COMPONENTS>>());
    systems.AddSystem(std::make_unique<ECSEngine::CollisionSystem<COMPONENTS>>());
    systems.AddSystem(std::make_unique<LanternSystem>());
    systems.AddSystem(std::make_unique<PickupSystem>());
    systems.AddSystem(std::make_unique<BrazierSystem>(MakeFlameAnimation(sprites)));
    systems.AddSystem(std::make_unique<GoalSystem>(MakeFlameAnimation(sprites)));
    systems.AddSystem(std::make_unique<ShadowSystem>());
    systems.AddSystem(std::make_unique<MothSystem>());
    const ECSEngine::SpriteID particleSprite = sprites.RegisterTexture(gResourcePath + "ui/white.png", kWhiteSource);
    systems.AddSystem(std::make_unique<ParticleSystem>(particleSprite));
    systems.AddSystem(std::make_unique<ECSEngine::ScoreSystem<COMPONENTS>>());
    systems.AddSystem(std::make_unique<ECSEngine::CameraSystem<COMPONENTS>>());
    systems.AddSystem(std::make_unique<AnimationSystem>());
    systems.AddSystem(std::make_unique<LightSystem>());
    systems.AddSystem(std::make_unique<ECSEngine::SpriteSystem<COMPONENTS>>(kParallax));
    systems.AddSystem(std::make_unique<ECSEngine::SpawnSystem<COMPONENTS>>());
    return scene;
}
