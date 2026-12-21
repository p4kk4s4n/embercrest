#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <vector>
#include "raylib.h"
#include "core/MathUtils.hpp"
#include "render/ChibiRig.hpp"

namespace ec {

enum class AshfangTier : uint8_t {
    RaiderScout = 0,     // Fast dagger lunges + torch
    CinderbowMarksman,   // Parriable ember crossbow bolts
    IronhideShieldBrute, // Tower shield blocking light frontal hits; needs heavy/spell/parry break
    HexPyreCultist,      // Delayed flame-pillar AoEs + ally enrage
    DreadBoarOutrider,   // Mounted on charging armored tusked chibi war-boar
    WarlordMalakor,      // Stronghold inner keep boss — 2 combat phases
    Count
};

enum class TelegraphKind : uint8_t {
    None = 0,
    AmberParriable,
    CrimsonUnblockable
};

enum class EnemyState : uint8_t {
    Idle = 0,
    Chase,
    Windup,
    Attack,
    Recover,
    Staggered,
    Charging, // Dread-Boar Outrider & Malakor Phase 2 lunge
    Dead
};

struct EnemyArchetypeSpec {
    AshfangTier tier = AshfangTier::RaiderScout;
    const char* name = "Ashfang Raider";
    float maxHp = 120.0f;
    float maxPosture = 70.0f;
    float moveSpeed = 5.4f;
    float attackRange = 2.6f;
    float damage = 18.0f;
    int xpReward = 45;
    int level = 3;
    float scale = 1.0f;
    bool isRanged = false;
    bool hasTowerShield = false;
    bool isBoss = false;
};

const EnemyArchetypeSpec& GetEnemyArchetype(AshfangTier tier);

struct EnemyUnit {
    int id = 0;
    int campId = -1; // -1 = quick training skirmish (F3)
    AshfangTier tier = AshfangTier::RaiderScout;
    bool isRanged = false;
    bool hasTowerShield = false;
    bool isBoss = false;
    std::string name;

    Vector3 homePos{0.0f, 0.0f, 0.0f};
    Vector3 pos{0.0f, 0.0f, 0.0f};
    float yaw = 0.0f;
    float scale = 1.0f;

    float hp = 120.0f;
    float maxHp = 120.0f;
    float posture = 70.0f;
    float maxPosture = 70.0f;
    int level = 3;

    EnemyState state = EnemyState::Idle;
    TelegraphKind telegraph = TelegraphKind::None;
    float stateTimer = 0.0f;
    float windupDuration = 0.70f;
    float attackCooldown = 0.8f;
    int swingCounter = 0;
    bool hitDelivered = false;
    int tauntedBySlot = -1;
    float tauntTimer = 0.0f;
    float slowTimer = 0.0f;

    // Tier-specific state
    bool shieldRaised = false;
    bool enraged = false;
    float enrageTimer = 0.0f;
    int bossPhase = 1; // 1 = standard, 2 = Ember Fury (<50% HP)
    float chargeTimer = 0.0f;
    Vector3 chargeDir{0.0f, 0.0f, 1.0f};
    float aoeCooldown = 3.5f;
    float enrageCooldown = 7.0f;

    ChibiRigState rig{};
};

struct EnemyAiCallbacks {
    std::function<void(EnemyUnit& attacker, int heroSlot, float damage, bool unblockable)> onMeleeHitHero;
    std::function<void(EnemyUnit& attacker, Vector3 origin, Vector3 dir, float speed, float damage, bool unblockable)> onFireBolt;
    std::function<void(Vector3 targetPos, float radius, float delaySec, float damage, Color color)> onQueueAoePillar;
    std::function<void(Vector3 center, float radius)> onEnrageAllies;
    std::function<void(Vector3 pos, const std::string& text, Color color, bool big)> onPopup;
    std::function<void(Vector3 pos, Color color, int count)> onBurst;
};

namespace EnemyAI {

EnemyUnit CreateEnemy(int id, int campId, AshfangTier tier, Vector3 pos, float yaw);
void UpdateEnemy(EnemyUnit& e,
                 std::vector<EnemyUnit>& allEnemies,
                 int targetSlot,
                 Vector3 targetPos,
                 bool hasTarget,
                 const std::function<float(float, float)>& heightFn,
                 const EnemyAiCallbacks& cb,
                 float globalTime,
                 float dt);

// Returns true if Ironhide Shield-Brute successfully blocks a light frontal attack
bool CheckShieldBruteBlock(const EnemyUnit& defender, Vector3 attackerPos, bool isHeavy, bool isSpell);

// Returns true if Warlord Malakor just transitioned from Phase 1 -> Phase 2
bool CheckMalakorPhaseTransition(EnemyUnit& boss);

} // namespace EnemyAI

} // namespace ec
