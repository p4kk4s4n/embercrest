#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>
#include "raylib.h"
#include "combat/SkillTree.hpp"
#include "combat/WeaponCatalog.hpp"
#include "coop/PartySession.hpp"
#include "core/Config.hpp"
#include "core/MathUtils.hpp"
#include "entities/EnemyAI.hpp"
#include "entities/PlayerClass.hpp"
#include "render/ChibiRig.hpp"
#include "world/CampBuilder.hpp"

namespace ec {

using RaiderState    = EnemyState;
using TrainingRaider = EnemyUnit;

struct HeroCombatState {
    WeaponId weaponId = WeaponId::BroadswordAndShield;
    int comboStep = 0; // 0..2 light, 3 heavy
    bool heavySwing = false;
    float attackTimer = 0.0f;
    float attackDuration = 0.34f;
    float comboWindowTimer = 0.0f;
    float attackBuffer = 0.0f;
    bool hitApplied = false;

    float parryWindowTimer = 0.0f; // 0.18s tap window
    bool blocking = false;
    bool prevBlockHeld = false;
    float guardBreakTimer = 0.0f;

    float riposteReadyTimer = 0.0f;
    int riposteTargetId = -1;
    float counterCastBonusTimer = 0.0f;
    float tempoBuffTimer = 0.0f;
    float bulwarkBuffTimer = 0.0f;

    std::array<float, 4> skillCooldowns{0.0f, 0.0f, 0.0f, 0.0f};
    float weaponForgeDmgMult = 1.0f;
    float weaponForgePostureMult = 1.0f;
    int xp = 0;
    int xpToNext = 100;
    int skillPoints = 2; // Start with 2 SP so players can immediately experiment in K menu
    SkillTree skillTree{};
};

struct CombatProjectile {
    Vector3 pos{0.0f, 0.0f, 0.0f};
    Vector3 vel{0.0f, 0.0f, 0.0f};
    float radius = 0.48f;
    float damage = 22.0f;
    float postureDmg = 20.0f;
    float life = 2.4f;
    bool fromPlayer = true;
    int ownerSlot = 0;
    bool homing = false;
    bool piercing = false;
    bool unblockable = false;
    Color color = {96, 224, 255, 255};
};

struct PendingAoeBlast {
    Vector3 pos{0.0f, 0.0f, 0.0f};
    float radius = 3.8f;
    float timer = 1.1f;
    float maxTime = 1.1f;
    float damage = 28.0f;
    Color color = {255, 68, 178, 255};
};

struct GroundRuneVfx {
    Vector3 pos{0.0f, 0.0f, 0.0f};
    float radius = 3.0f;
    float age = 0.0f;
    float maxAge = 0.8f;
    Color color = GOLD;
    int kind = 0; // 0=ring, 1=sunbeam pillar, 2=snare caltrops, 3=crater, 4=hex parry ring
};

struct SparkParticle {
    Vector3 pos{0.0f, 0.0f, 0.0f};
    Vector3 vel{0.0f, 0.0f, 0.0f};
    float life = 0.4f;
    float maxLife = 0.4f;
    float size = 0.14f;
    Color color = GOLD;
};

struct FloatingPopup {
    Vector3 worldPos{0.0f, 0.0f, 0.0f};
    std::string text;
    float age = 0.0f;
    float lifetime = 1.0f;
    Color color = WHITE;
    bool big = false;
};

struct CombatInput {
    bool lightAttackPressed = false;
    bool heavyAttackPressed = false;
    bool blockHeld          = false;
    bool parryTapPressed    = false;
    std::array<bool, 4> skillPressed{false, false, false, false};
};

class CombatSystem {
public:
    void InitForParty(const PartySession& party);
    void SyncClassWeapon(int slotIdx, HeroClassId cls);
    void EquipWeapon(int slotIdx, WeaponId weaponId);

    // Populate all 4 km open-world camp & Stronghold enemies (including Warlord Malakor)
    void PopulateFromCamps(const std::vector<EnemyCamp>& camps);
    std::string UpdateCampClears(std::vector<EnemyCamp>& camps, PartySession& party);

    // F3 toggle for quick Ashfang skirmish spawn near player
    bool ToggleTrainingRaiders(Vector3 anchorPos, const std::function<float(float, float)>& heightFn);
    void SpawnRaiders(Vector3 anchorPos, const std::function<float(float, float)>& heightFn);
    void ClearRaiders();
    bool RaidersActive() const { return raidersEnabled_; }

    // Headless-safe simulation step. Returns active time-scale (0.0 during 40ms hitstop, 0.25 during parry slow-mo)
    float Step(PartySession& party,
               const CombatInput& localCombat,
               std::array<ChibiRigState, 4>& partyRigs,
               const std::function<float(float, float)>& heightFn,
               float globalTime,
               float dt);

    // Direct helpers for unit testing parry/block/crimson/shield-brute/boss mechanics
    void SetOnEnemyKilled(std::function<void(AshfangTier)> cb) { onEnemyKilled_ = std::move(cb); }
    void SpawnDrakefireBolt(Vector3 origin, Vector3 dir, float dmg) {
        CombatProjectile p{};
        p.pos = origin;
        p.vel = {dir.x * 34.0f, dir.y * 34.0f, dir.z * 34.0f};
        p.radius = 1.05f;
        p.damage = dmg;
        p.postureDmg = 45.0f;
        p.life = 1.9f;
        p.fromPlayer = true;
        p.ownerSlot = 0;
        p.piercing = true;
        p.color = {255, 134, 32, 255};
        projectiles_.push_back(p);
    }
    void ResolveIncomingHitOnHero(PartySession& party, int heroSlot, EnemyUnit* attacker,
                                  float damage, bool unblockable, bool isProjectile);
    void ApplyDamageToEnemy(PartySession& party, int attackerSlot, EnemyUnit& r,
                            float dmg, float postureDmg, bool isRiposte,
                            bool isHeavy = false, bool isSpell = false);

    std::array<HeroCombatState, 4>& HeroStates() { return heroStates_; }
    const std::array<HeroCombatState, 4>& HeroStates() const { return heroStates_; }
    std::vector<EnemyUnit>& Raiders() { return raiders_; }
    const std::vector<EnemyUnit>& Raiders() const { return raiders_; }

    const EnemyUnit* GetActiveBoss(Vector3 playerPos, float maxDist = 78.0f) const;

    const std::vector<CombatProjectile>& Projectiles() const { return projectiles_; }
    const std::vector<PendingAoeBlast>& PendingAoes() const  { return pendingAoes_; }
    const std::vector<GroundRuneVfx>& Runes() const          { return runes_; }
    const std::vector<SparkParticle>& Particles() const      { return particles_; }
    const std::vector<FloatingPopup>& Popups() const         { return popups_; }

    float HitstopTimer() const { return hitstopTimer_; }
    float SlowMoTimer() const  { return slowMoTimer_; }
    float CurrentTimeScale() const {
        if (hitstopTimer_ > 0.0f) return 0.0f;
        if (slowMoTimer_ > 0.0f)  return PARRY_SLOWMO_SCALE;
        return 1.0f;
    }

    int FindRiposteTargetId(const PartyMemberSlot& hero) const;
    void SpawnBurst(Vector3 pos, Color color, int count, float speed = 7.0f, float size = 0.14f);
    void PushPopup(Vector3 pos, const std::string& text, Color color, bool big = false);

private:
    void TriggerAttack(PartySession& party, int slotIdx, bool heavy, ChibiRigState& rig);
    void CastClassSkill(PartySession& party, int slotIdx, int skillIdx, ChibiRigState& rig);
    void RunAICompanionCombat(PartySession& party, int slotIdx, ChibiRigState& rig, float dt);
    void GrantXp(PartySession& party, int slotIdx, int xp);
    void UpdateEnemies(PartySession& party, const std::function<float(float, float)>& heightFn, float globalTime, float dt);
    void UpdatePendingAoes(PartySession& party, float dt);
    void UpdateVfx(float dt);

    std::array<HeroCombatState, 4> heroStates_{};
    std::vector<EnemyUnit> raiders_;
    int nextEnemyId_ = 1000;
    bool raidersEnabled_ = false;
    Vector3 raiderAnchor_{0.0f, 0.0f, -6.5f};

    float hitstopTimer_ = 0.0f;
    float slowMoTimer_ = 0.0f;
    std::function<void(AshfangTier)> onEnemyKilled_;
    Rng rng_{0xC03BA72026ULL};

    std::vector<CombatProjectile> projectiles_;
    std::vector<PendingAoeBlast> pendingAoes_;
    std::vector<GroundRuneVfx> runes_;
    std::vector<SparkParticle> particles_;
    std::vector<FloatingPopup> popups_;
};

} // namespace ec
