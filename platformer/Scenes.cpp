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
#include "systems/HudSystem.h"

// Builds the four scenes. Menu screens use a fixed kUiWidth x kUiHeight view,
// so they scale with the window (bonus 2); gameplay uses the camera.

namespace {

// The UI images in assets/ui/, each used whole.
const ECSEngine::Rect kWhiteSource{{0.f, 0.f}, 4.f, 4.f};
const ECSEngine::Rect kTitleSource{{0.f, 0.f}, 800.f, 140.f};
const ECSEngine::Rect kPromptsSource{{0.f, 0.f}, 600.f, 100.f};
const ECSEngine::Rect kPausedSource{{0.f, 0.f}, 600.f, 160.f};
const ECSEngine::Rect kVictorySource{{0.f, 0.f}, 640.f, 330.f};
const ECSEngine::Rect kKeySource{{0.f, 0.f}, 96.f, 96.f};     // ui/key_e.png and key_f.png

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

// A key prompt (e.g. "ui/key_e.png") in the world, unshaded so it glows in the dark
void AddKeyPrompt(EngineViewT& engine, Scene& scene, ECSEngine::Point2D at, const std::string& file) {
    const ECSEngine::SpriteID sprite = engine.GetSpriteManager().RegisterTexture(gResourcePath + file, kKeySource);
    AddSprite(scene, sprite, {at.x + 8.0f, at.y + 8.0f}, 48.0f, 48.0f, kLayerWorld);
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
    std::uniform_real_distribution<float> offset(-120.0f, 120.0f);
    std::uniform_real_distribution<float> speed(-2.0f, 2.0f);
    std::uniform_int_distribution<int> startFrame(0, 2);
    auto& entities = scene.GetEntityManager();
    for (int i = 0; i < count; ++i) {
        const ECSEngine::Point2D at{center.x + offset(rng), center.y + offset(rng)};
        const ECSEngine::EntityID id = AddSprite(scene, anim.clips[kAnimIdle][0], at, 24.0f, 24.0f, kLayerWorld);
        entities.GetComponent<ECSEngine::SpriteComponent>(id).tint = kMothTint;
        entities.AddComponent(id, ECSEngine::MovementComponent{{speed(rng), speed(rng)}});
        ECSEngine::CollisionComponent box{};
        box.tilesOnly = 1;
        box.collisionBox = {{4.0f, 4.0f}, 16.0f, 16.0f};  // inside the 24x24 sprite
        box.previousCollisionBox = {{at.x + 4.0f, at.y + 4.0f}, 16.0f, 16.0f};  // world space
        entities.AddComponent(id, box);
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

    ECSEngine::Point2D playerStart{832.0f, 496.0f};
    LoadMap(engine, *scene, gResourcePath, "far_wall.map", kLayerFarWall, "", lighting, {24, 25, 34});
    LoadMap(engine, *scene, gResourcePath, "stalactites.map", kLayerStalactites, "", lighting, {40, 40, 52});
    LoadMap(engine, *scene, gResourcePath, "near_rocks.map", kLayerNearRocks, "", lighting, {62, 58, 68});
    LoadMap(engine, *scene, gResourcePath, "foreground.map", kLayerForeground, "", lighting, {70, 60, 75, 170});
    const std::vector<MapMarker> markers{LoadMap(engine, *scene, gResourcePath, "cave.map", kLayerWorld, "POBGDMef", lighting)};

    std::mt19937 mothRng(12);  // fixed seed, so the swarms start the same every run
    for (const MapMarker& marker : markers) {
        switch (marker.symbol) {
            case 'P':
                // Player sprite is 80 px tall in a 64 px tile
                // move by 16 px so feet touch the floor
                playerStart = {marker.loc.x, marker.loc.y - 16.0f};
                break;
            case 'O':
                AddOilDrop(engine, *scene, {marker.loc.x + 8.0f, marker.loc.y + 8.0f}, lighting);
                break;
            case 'B':
                entities.AddComponent(AddTorch(engine, *scene, marker.loc, 64.0f), BrazierComponent());
                break;
            case 'G':
                entities.AddComponent(
                    AddTorch(engine, *scene, {marker.loc.x, marker.loc.y - 64.0f}, 128.0f),
                    GoalComponent()
                );
                break;
            case 'D':
                AddShadow(engine, *scene, marker.loc, dissolve);
                break;
            case 'M':
                AddMothSwarm(engine, *scene, marker.loc, 22, mothRng);
                break;
            case 'e':
                AddKeyPrompt(engine, *scene, marker.loc, "ui/key_e.png");
                break;
            case 'f':
                AddKeyPrompt(engine, *scene, marker.loc, "ui/key_f.png");
                break;
            default:
                break;
        }
    }

    // Player
    const AnimationComponent playerAnim{MakePlayerAnimation(sprites)};
    const ECSEngine::EntityID player   {entities.CreateEntity("player")};
    entities.AddComponent(player, ECSEngine::LocationComponent{playerStart});
    entities.AddComponent(player, ECSEngine::MovementComponent{});
    entities.AddComponent(player, ECSEngine::GravityComponent{{0.0f, 2.0f}});
    entities.AddComponent(player, ECSEngine::InputComponent{player});
    entities.AddComponent(player, ECSEngine::RespawnComponent{playerStart});
    entities.AddComponent(player, ECSEngine::SpriteComponent{playerAnim.clips[kAnimIdle][0], {{0.0f, 0.0f}, 80.0f, 80.0f}, true});
    entities.AddComponent(player, playerAnim);
    entities.AddComponent(player, LanternComponent{});
    entities.AddComponent(player, LightComponent{260.0f, 0.03f});
    ECSEngine::CollisionComponent playerCollision{};
    playerCollision.collisionBox = {{15.0f, 18.0f}, 50.0f, 62.0f};
    playerCollision.previousCollisionBox = playerCollision.collisionBox;
    entities.AddComponent(player, playerCollision);
    entities.AddComponent(player, ECSEngine::CameraFollower{player});

    // Score: three digits in the top-left corner in window pixels
    ECSEngine::ScoreComponent score{};
    const auto digits{RegisterDigits(sprites)};
    std::copy(digits.begin(), digits.end(), score.digitTextureID);
    for (int i{0}; i < 3; i++) {
        const ECSEngine::EntityID digit{entities.CreateEntity("score digit")};
        entities.AddComponent(digit, ECSEngine::LocationComponent{{16.0f + 40.0f * i, 16.0f}});
        entities.AddComponent(digit, ECSEngine::SpriteComponent{digits[0], {{0.0f, 0.0f}, 48.0f, 48.0f}, false, kLayerHud});
        score.digitID[i] = digit;
    }
    const ECSEngine::EntityID scoreEntity{entities.CreateEntity("score")};
    entities.AddComponent(scoreEntity, score);

    // Oil bar under the score: a dark back with the fill drawn on top of it
    const ECSEngine::SpriteID white{sprites.RegisterTexture(gResourcePath + "ui/white.png", kWhiteSource)};
    const ECSEngine::EntityID oilBack{AddSprite(*scene, white, {14.0f, 70.0f}, HudSystem::kBarWidth + 4.0f,
                                                HudSystem::kBarHeight + 4.0f, kLayerHud, false)};
    entities.GetComponent<ECSEngine::SpriteComponent>(oilBack).tint = sf::Color{20, 16, 24};
    const ECSEngine::EntityID oilFill{AddSprite(*scene, white, {16.0f, 72.0f}, HudSystem::kBarWidth,
                                                HudSystem::kBarHeight, kLayerHud, false)};

    // Camera (10 tiles fill the window height)
    const float kWorldHeight{10 * 64.0f};
    const float w{static_cast<float>(kWindowWidth)};
    const float h{static_cast<float>(kWindowHeight)};

    ECSEngine::CameraComponent camera{};
    camera.position = {playerStart.x, playerStart.y};
    camera.worldUnitsPerPixel = kWorldHeight / h;
    camera.hardExclusion = {{0.4f * w, 0.0f}, 0.2f * w, h};   // player stays between 40% and 60%
    camera.softExclusion = {{0.45f * w, 0.0f}, 0.1f * w, h};  // camera starts easing past 45% / 55%
    camera.speed = 0.05f;
    camera.followY = true;
    camera.hardExclusionY = {{0.0f, 0.1f * h}, w, 0.8f * h};
    camera.softExclusionY = {{0.0f, 0.3f * h}, w, 0.4f * h};

    const ECSEngine::EntityID cameraEntity{entities.CreateEntity("camera")};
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
    systems.AddSystem(std::make_unique<ParticleSystem>(white));
    systems.AddSystem(std::make_unique<ECSEngine::ScoreSystem<COMPONENTS>>());
    systems.AddSystem(std::make_unique<HudSystem>(oilFill));
    systems.AddSystem(std::make_unique<ECSEngine::CameraSystem<COMPONENTS>>());
    systems.AddSystem(std::make_unique<AnimationSystem>());
    systems.AddSystem(std::make_unique<LightSystem>());
    systems.AddSystem(std::make_unique<ECSEngine::SpriteSystem<COMPONENTS>>(kParallax));
    systems.AddSystem(std::make_unique<ECSEngine::SpawnSystem<COMPONENTS>>());
    return scene;
}
