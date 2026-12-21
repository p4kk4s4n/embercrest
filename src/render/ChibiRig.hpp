#pragma once

#include <array>
#include <cstdint>
#include "raylib.h"
#include "core/MathUtils.hpp"
#include "combat/WeaponCatalog.hpp"
#include "entities/PlayerClass.hpp"
#include "render/ShaderPipeline.hpp"

namespace ec {

// Canonical 15-bone skeleton matching ARCHITECTURE.md
enum class BoneId : uint8_t {
    Root = 0,
    Pelvis,
    Torso,
    Head,
    ShoulderL,
    ArmL,
    HandL,
    ShoulderR,
    ArmR,
    HandR,
    HipL,
    FootL,
    HipR,
    FootR,
    CapeRoot,
    Count
};

// Canonical 5 equipment sockets matching ARCHITECTURE.md
enum class SocketId : uint8_t {
    HeadgearSocket = 0,
    CapeRootSocket,
    WeaponSocket,
    OffhandSocket,
    MountSeatSocket,
    Count
};

enum class ChibiAnimState : uint8_t {
    Idle = 0,
    Run,
    DodgeRoll,
    HitFlinch,
    CampfireSeated,
    ComboLight1,
    ComboLight2,
    ComboLight3,
    ComboHeavy,
    SpellCast,
    Block,
    Parry,
    GuardBreak,
    Riposte
};

struct BoneTransform {
    Vector3 pos{0.0f, 0.0f, 0.0f};
    Quaternion rot{0.0f, 0.0f, 0.0f, 1.0f};
    Vector3 scale{1.0f, 1.0f, 1.0f};
};

// Per-character hierarchical animation state (headless-safe for unit testing!)
struct ChibiRigState {
    static constexpr size_t kBoneCount   = static_cast<size_t>(BoneId::Count);
    static constexpr size_t kSocketCount = static_cast<size_t>(SocketId::Count);

    ChibiAnimState state     = ChibiAnimState::Idle;
    ChibiAnimState prevState = ChibiAnimState::Idle;
    float stateTime     = 0.0f;
    float prevStateTime = 0.0f;
    float blendAlpha    = 1.0f; // 0->1 smooth QuatSlerp cross-fade
    float moveSpeedNorm = 0.0f;
    float yaw           = 0.0f;
    Quaternion facingRot{0.0f, 0.0f, 0.0f, 1.0f};

    SpringDamper capeSpring{};
    SpringDamper squashSpring{};
    float hitFlashTimer = 0.0f;
    Color hitFlashColor = {255, 118, 108, 255};

    // Exported from WeaponSocket for Hermite RibbonTrail & reach capsule hitbox
    Vector3 weaponBaseWorld{0.0f, 1.0f, 0.0f};
    Vector3 weaponTipWorld{0.0f, 2.0f, 0.0f};
    bool weaponSwingActive = false;

    std::array<BoneTransform, kBoneCount> localPose{};
    std::array<Matrix, kBoneCount> worldBones{};
    std::array<Matrix, kSocketCount> worldSockets{};

    ChibiRigState();

    void SetAnimState(ChibiAnimState next);
    void TriggerHitFlinch(float duration = 0.34f);
    void TriggerFlash(Color color, float duration = 0.16f);
    void UpdateTimers(float dt, float speedNorm, float targetYaw, ChibiAnimState desiredState);

    // Evaluates full parent->child transform tree & sockets (pure CPU, no GPU required)
    void EvaluatePose(Vector3 worldPos, float globalTime, float bladeBaseY = 0.20f, float bladeTipY = 1.28f);
};

// Pre-built high-subdivision procedural chibi body & 6-class gear mesh library
class ChibiRigLibrary {
public:
    bool Init();
    void Shutdown();
    bool IsReady() const { return ready_; }

    void DrawCharacter(RenderPass pass,
                       ShaderPipeline& pipeline,
                       const PlayerClassDef& cls,
                       const ChibiRigState& rig,
                       float globalTime,
                       WeaponId equippedWeapon) const;

    // Ashfang Training Raider (Amber parriable vs Crimson unblockable telegraph)
    void DrawAshfangRaider(RenderPass pass,
                           ShaderPipeline& pipeline,
                           const ChibiRigState& rig,
                           bool isRanged,
                           int telegraphKind, // 0=none, 1=amber, 2=crimson
                           float globalTime) const;

    // All 6 Phase 4 Ashfang Legion enemy tiers (tierIndex: 0=Scout, 1=Marksman,
    // 2=Shield-Brute, 3=Hex-Pyre Cultist, 4=Dread-Boar Outrider, 5=Warlord Malakor)
    void DrawAshfangEnemy(RenderPass pass,
                          ShaderPipeline& pipeline,
                          const ChibiRigState& rig,
                          int tierIndex,
                          int telegraphKind,
                          bool enraged,
                          int bossPhase,
                          float scale,
                          float globalTime) const;

    // Phase 5: 6 chibi quest-giving NPC archetypes + bobbing overhead 3D quest beacons
    // archetypeIdx: 0=Elder, 1=Blacksmith, 2=Wayfinder, 3=Herbalist, 4=Guildmaster, 5=Dragon-Keeper
    // beaconKind: 0=None, 1=GoldStory (!), 2=SilverSide (!), 3=TurnIn (?)
    void DrawNpc(RenderPass pass,
                 ShaderPipeline& pipeline,
                 const ChibiRigState& rig,
                 int archetypeIdx,
                 int beaconKind,
                 float globalTime) const;

    static BoneTransform SampleKeyframePose(ChibiAnimState state, float t, float speedNorm,
                                            float globalTime, float capeLag, BoneId bone);

private:
    bool ready_ = false;

    // Shared 1:2 Chibi Body & 3D Expressive Face Meshes
    Mesh headMesh_{};
    Mesh cheekBlushMesh_{};
    Mesh eyeScleraMesh_{};
    Mesh eyeIrisMesh_{};
    Mesh eyePupilMesh_{};
    Mesh eyeSparkleMesh_{};
    Mesh browMesh_{};
    Mesh smileMesh_{};
    Mesh spectaclesMesh_{};

    Mesh hairShortMesh_{};
    Mesh hairSpikyMesh_{};
    Mesh hairLongBlondeMesh_{};
    Mesh hairBobMesh_{};

    Mesh torsoMesh_{};
    Mesh robeSkirtMesh_{};
    Mesh armMesh_{};
    Mesh legMesh_{};
    Mesh bootMesh_{};
    Mesh pauldronMesh_{};

    // Flowing Cubic Bezier Capes & Back Gear
    Mesh capeMesh_{};
    Mesh shortCapeMesh_{};
    Mesh crimsonScarfMesh_{};
    Mesh arrowQuiverMesh_{};

    // 6 Class Headgears
    Mesh silverHelmMesh_{};
    Mesh emeraldHoodMesh_{};
    Mesh wizardHatMesh_{};
    Mesh haloCircletMesh_{};
    Mesh tealBeretMesh_{};

    // 6 Class Weapons & Offhands
    Mesh broadswordMesh_{};
    Mesh crestShieldMesh_{};
    Mesh curvedBladeMesh_{};
    Mesh huntingKnifeMesh_{};
    Mesh recurveBowMesh_{};
    Mesh crystalStaffMesh_{};
    Mesh crystalGemMesh_{};
    Mesh wingedMaceMesh_{};
    Mesh radiantOrbMesh_{};
    Mesh luteWandMesh_{};
    Mesh sideRapierMesh_{};
    // Additional Phase 3 catalog weapons
    Mesh greatswordMesh_{};
    Mesh halberdMesh_{};
    Mesh warHammerMesh_{};
    Mesh hammerRuneMesh_{};

    // Ashfang Training Raider gear
    Mesh raiderHelmMesh_{};
    Mesh raiderMaceMesh_{};
    Mesh raiderShieldMesh_{};

    // Phase 4: All 6 Ashfang Legion enemy tier meshes
    Mesh torchMesh_{};
    Mesh crossbowMesh_{};
    Mesh brazierStaffMesh_{};
    Mesh warBoarBodyMesh_{};
    Mesh warBoarArmorMesh_{};
    Mesh malakorHelmMesh_{};
    Mesh moltenCleaverMesh_{};

    // Phase 5: 6 Chibi Quest-Giving NPC meshes & overhead beacons
    Mesh npcBeardMesh_{};
    Mesh npcLanternStaffMesh_{};
    Mesh npcScrollMesh_{};
    Mesh npcGogglesMesh_{};
    Mesh npcForgeHammerMesh_{};
    Mesh npcHorseshoeMesh_{};
    Mesh npcSpyglassMesh_{};
    Mesh npcFlowerCrownMesh_{};
    Mesh npcHerbBasketMesh_{};
    Mesh npcGreenFlaskMesh_{};
    Mesh npcLedgerBookMesh_{};
    Mesh npcCoinPouchMesh_{};
    Mesh npcSaddleMesh_{};
    Mesh npcWhistleMesh_{};
    Mesh beaconExclaimMesh_{};
    Mesh beaconQuestionMesh_{};
};

} // namespace ec
