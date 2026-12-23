#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>
#include "raylib.h"
#include "audio/SynthAudio.hpp"
#include "combat/CombatSystem.hpp"
#include "coop/PartySession.hpp"
#include "core/AutoUpdater.hpp"
#include "core/Config.hpp"
#include "core/MathUtils.hpp"
#include "core/SaveSystem.hpp"
#include "entities/MountSystem.hpp"
#include "entities/NPCQuestGiver.hpp"
#include "entities/PlayerClass.hpp"
#include "render/CameraRig.hpp"
#include "render/ChibiRig.hpp"
#include "render/ChibiSpriteRenderer.hpp"
#include "render/ProceduralMesh.hpp"
#include "render/RibbonTrail.hpp"
#include "render/ShaderPipeline.hpp"
#include "render/WorldTextures.hpp"
#include "story/ProceduralDialogue.hpp"
#include "story/VengeanceStoryManager.hpp"
#include "ui/HudRenderer.hpp"
#include "ui/TouchController.hpp"
#include "world/CampBuilder.hpp"
#include "world/SettlementBuilder.hpp"
#include "world/WorldGen.hpp"

namespace ec {

struct LaunchOptions {
    GraphicsTier tier = DefaultGraphicsTier();
    int initialClass  = 0;
    bool skipPrologue = false;
    bool startHost    = false;
    bool startClient  = false;
    std::string hostIp = "127.0.0.1";
    uint16_t port     = 27045;
    int smokeFrames   = 0;
};

enum class GameMode : uint8_t {
    PrologueCampfire = 0,
    Exploring
};

struct MeadowProp {
    Vector3 pos{0.0f, 0.0f, 0.0f};
    float scale = 1.0f;
    float yaw = 0.0f;
    int kind = 0; // 0 = oak tree, 1 = pine tree, 2 = boulder
};

struct SmokePuff {
    Vector3 pos{0.0f, 0.0f, 0.0f};
    Vector3 vel{0.0f, 0.0f, 0.0f};
    float age = 0.0f;
    float maxAge = 3.0f;
    float size = 0.5f;
    Color color = GRAY;
};

class GameApp {
public:
    bool Init(const LaunchOptions& opts);
    void UpdateDrawFrame();
    void Shutdown();

    bool ShouldQuit() const { return shouldQuit_; }
    float SampleMeadowHeight(float x, float z) const;

private:
    void BuildMeadowAndProps();
    void BuildOakhavenRuinsMeshes();
    void EnterExploration(int classIdx);
    void TeleportPlayer(float wx, float wz);
    void ShowToast(const std::string& msg, float duration = 3.2f);
    void UpdateCampfireScene(float dt);
    void UpdateExploration(float dt);
    void RenderScenePass(RenderPass pass);
    void ApplyHudActions(const HudActions& act);

    LaunchOptions opts_{};
    GameMode mode_ = GameMode::PrologueCampfire;
    int selectedClass_ = 0;
    bool shouldQuit_ = false;
    bool cursorLocked_ = false;
    bool settingsOpen_ = false;
    bool skillMenuOpen_ = false;
    bool worldMapOpen_ = false;
    bool journalOpen_ = false;
    bool diagPanelOpen_ = false;
    bool subtitlesEnabled_ = true;
    int  dialogueNpcId_ = -1;
    float climbBarkTimer_ = 0.0f;
    float travelBarkTimer_ = 0.0f;
    int  manualLayerOverride_ = -1;
    bool fxaaEnabled_ = true;
    bool bloomEnabled_ = true;
    bool outlinesEnabled_ = true;
    bool hd2dSpritesEnabled_ = true;
    GraphicsTier activeTier_ = DefaultGraphicsTier();

    float globalTime_ = 0.0f;
    float accumulator_ = 0.0f;
    uint32_t simTick_ = 0;
    int framesRendered_ = 0;
    size_t sampleRigTriCount_ = 4280;

    std::string toastText_;
    float toastTimer_ = 0.0f;

    ShaderPipeline pipeline_;
    CameraRig cameraRig_;
    ChibiRigLibrary rigLib_;
    PartySession party_;
    CombatSystem combat_;
    HudRenderer hud_;

    // Phase 4: Seeded 4 km x 4 km Open World, 9 Villages & Full Ashfang Stronghold
    WorldGen world_;
    SettlementBuilder settlements_;
    CampBuilder camps_;
    Texture2D worldMapTex_{};

    // Phase 5: 6 Chibi Quest-Giving NPC Archetypes & Vengeance Storyline
    NpcManager npcs_;
    VengeanceStoryManager story_;

    // Phase 6: Reference-Calibrated Audio, Procedural Dialogue, Mounts (Horse & Sky-Drake)
    SynthAudio audio_;
    ProceduralDialogueEngine dialogue_;
    MountSystem mounts_;
    TouchController touchCtrl_;
    TouchFrameOutput lastTouchOut_{};

    // HD-2D Paper Chibi Sprite Renderer, Procedural 2D World Textures & Auto-Updater
    ChibiSpriteRenderer sprites_;
    WorldTextures worldTex_;
    AutoUpdater updater_;
    std::array<SpriteFlipState, 4> partyFlip_{};
    std::array<SpriteFlipState, HERO_CLASS_COUNT> campfireFlip_{};
    std::vector<SpriteFlipState> enemyFlip_;

    void PerformQuickSave();
    void PerformQuickLoad();
    void TriggerHeroBark(HeroBarkTrigger trig, bool force = false);

    // Prologue campfire rigs (all 6 classes gathered around Oakhaven campfire)
    std::array<ChibiRigState, HERO_CLASS_COUNT> campfireRigs_{};
    // Active 4-slot party rigs & Hermite slash ribbon trails
    std::array<ChibiRigState, 4> partyRigs_{};
    std::array<RibbonTrail, 4> partyTrails_{};

    std::vector<MeadowProp> props_;
    std::vector<ColliderSphere> camSpheres_;
    std::vector<ColliderAABB> camBoxes_;
    std::vector<SmokePuff> smokePuffs_;
    Rng smokeRng_{0xC47F14E2026ULL};

    Vector3 campfirePos_{0.0f, 0.0f, 0.0f};
    Vector3 sigilPos_{0.0f, 0.0f, -15.5f};

    Texture2D meadowTex_{};
    Mesh meadowMesh_{};
    Mesh oakTreeMesh_{};
    Mesh pineTreeMesh_{};
    Mesh boulderMesh_{};

    // Oakhaven Ruins & Twilight Campfire Meshes
    Mesh campfireLogsMesh_{};
    Mesh campfireFlameMesh_{};
    Mesh ruinedCottageMesh_{};
    Mesh ashfangSigilMesh_{};
    Mesh sigilRuneMesh_{};
};

} // namespace ec
