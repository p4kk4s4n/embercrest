#include "combat/CombatSystem.hpp"

#include <algorithm>
#include <cmath>

namespace ec {

inline Vector3 ToVec3(PartyVec3 v) { return {v.x, v.y, v.z}; }

void CombatSystem::InitForParty(const PartySession& party) {
    for (int i = 0; i < 4; ++i) {
        auto& hs = heroStates_[static_cast<size_t>(i)];
        hs = HeroCombatState{};
        hs.weaponId = GetDefaultWeaponForClass(static_cast<HeroClassId>(party.Slots()[static_cast<size_t>(i)].classId));
    }
    projectiles_.clear();
    pendingAoes_.clear();
    runes_.clear();
    particles_.clear();
    popups_.clear();
    hitstopTimer_ = 0.0f;
    slowMoTimer_ = 0.0f;
}

void CombatSystem::SyncClassWeapon(int slotIdx, HeroClassId cls) {
    if (slotIdx < 0 || slotIdx >= 4) return;
    heroStates_[static_cast<size_t>(slotIdx)].weaponId = GetDefaultWeaponForClass(cls);
}

void CombatSystem::EquipWeapon(int slotIdx, WeaponId weaponId) {
    if (slotIdx < 0 || slotIdx >= 4) return;
    heroStates_[static_cast<size_t>(slotIdx)].weaponId = weaponId;
}

void CombatSystem::PopulateFromCamps(const std::vector<EnemyCamp>& camps) {
    raiders_.clear();
    pendingAoes_.clear();
    nextEnemyId_ = 1;
    for (const auto& camp : camps) {
        for (const auto& sp : camp.spawns) {
            const AshfangTier tier = static_cast<AshfangTier>(std::clamp(sp.tier, 0, static_cast<int>(AshfangTier::Count) - 1));
            raiders_.push_back(EnemyAI::CreateEnemy(nextEnemyId_++, camp.id, tier, sp.pos, sp.yaw));
        }
    }
}

std::string CombatSystem::UpdateCampClears(std::vector<EnemyCamp>& camps, PartySession& party) {
    for (auto& camp : camps) {
        if (camp.cleared || camp.spawns.empty()) continue;
        bool anyAlive = false;
        for (const auto& e : raiders_) {
            if (e.campId == camp.id && e.state != EnemyState::Dead) {
                anyAlive = true;
                break;
            }
        }
        if (!anyAlive) {
            camp.cleared = true;
            camp.lootClaimed = true;
            const int bonusXp = (camp.zone == CampZone::AshfangStronghold) ? 600
                              : ((camp.zone == CampZone::PerimeterWarCamp) ? 240
                              : ((camp.zone == CampZone::MidPalisade) ? 140 : 80));
            for (int i = 0; i < 4; ++i) {
                if (party.Slots()[static_cast<size_t>(i)].mode != PartySlotMode::Open) {
                    GrantXp(party, i, bonusXp);
                }
            }
            if (camp.zone != CampZone::OuterScout) {
                heroStates_[0].skillPoints += 1;
            }
            return camp.name + " CLEARED!";
        }
    }
    return {};
}

bool CombatSystem::ToggleTrainingRaiders(Vector3 anchorPos, const std::function<float(float, float)>& heightFn) {
    if (raidersEnabled_) {
        ClearRaiders();
        return false;
    }
    SpawnRaiders(anchorPos, heightFn);
    return true;
}

void CombatSystem::SpawnRaiders(Vector3 anchorPos, const std::function<float(float, float)>& heightFn) {
    // Remove previous F3 training squad while keeping world camp enemies intact
    raiders_.erase(std::remove_if(raiders_.begin(), raiders_.end(),
                                  [](const EnemyUnit& e) { return e.campId == -1; }),
                   raiders_.end());
    raiderAnchor_ = anchorPos;
    raidersEnabled_ = true;

    auto add = [&](AshfangTier tier, float ox, float oz) {
        const float x = anchorPos.x + ox;
        const float z = anchorPos.z + oz;
        const float y = heightFn ? heightFn(x, z) : anchorPos.y;
        raiders_.push_back(EnemyAI::CreateEnemy(nextEnemyId_++, -1, tier, {x, y, z}, 0.0f));
    };

    add(AshfangTier::RaiderScout,         -3.2f,  0.0f);
    add(AshfangTier::IronhideShieldBrute,  3.2f, -1.2f);
    add(AshfangTier::CinderbowMarksman,    0.0f, -6.5f);
    add(AshfangTier::HexPyreCultist,       4.8f, -6.8f);
}

void CombatSystem::ClearRaiders() {
    raiders_.erase(std::remove_if(raiders_.begin(), raiders_.end(),
                                  [](const EnemyUnit& e) { return e.campId == -1; }),
                   raiders_.end());
    projectiles_.clear();
    pendingAoes_.clear();
    raidersEnabled_ = false;
}

const EnemyUnit* CombatSystem::GetActiveBoss(Vector3 playerPos, float maxDist) const {
    for (const auto& e : raiders_) {
        if (e.isBoss && e.state != EnemyState::Dead &&
            Dist2D(playerPos.x, playerPos.z, e.pos.x, e.pos.z) <= maxDist) {
            return &e;
        }
    }
    return nullptr;
}

void CombatSystem::SpawnBurst(Vector3 pos, Color color, int count, float speed, float size) {
    for (int i = 0; i < count; ++i) {
        SparkParticle p{};
        p.pos = pos;
        const float a = rng_.Range(0.0f, kTwoPi);
        const float up = rng_.Range(0.25f, 1.0f);
        const float spd = speed * rng_.Range(0.45f, 1.15f);
        p.vel = {std::cos(a) * spd, up * spd * 0.85f, std::sin(a) * spd};
        p.maxLife = rng_.Range(0.24f, 0.52f);
        p.life = p.maxLife;
        p.size = size * rng_.Range(0.7f, 1.3f);
        p.color = color;
        particles_.push_back(p);
    }
}

void CombatSystem::PushPopup(Vector3 pos, const std::string& text, Color color, bool big) {
    popups_.push_back({pos, text, 0.0f, big ? 1.3f : 0.9f, color, big});
}

int CombatSystem::FindRiposteTargetId(const PartyMemberSlot& hero) const {
    float bestD = 5.0f;
    int bestId = -1;
    for (const auto& r : raiders_) {
        if (r.state != EnemyState::Staggered) continue;
        const float d = Dist2D(hero.pos.x, hero.pos.z, r.pos.x, r.pos.z);
        if (d < bestD) { bestD = d; bestId = r.id; }
    }
    return bestId;
}

void CombatSystem::GrantXp(PartySession& party, int slotIdx, int xp) {
    auto& hs = heroStates_[static_cast<size_t>(slotIdx)];
    auto& slot = party.SlotsMutable()[static_cast<size_t>(slotIdx)];
    hs.xp += xp;
    while (hs.xp >= hs.xpToNext) {
        hs.xp -= hs.xpToNext;
        slot.level += 1;
        hs.skillPoints += 1;
        hs.xpToNext = 100 + (slot.level - 1) * 55;
        slot.maxHp += 18.0f;
        slot.hp = slot.maxHp;
        slot.mana = slot.maxMana;
        PushPopup({slot.pos.x, slot.pos.y + 2.4f, slot.pos.z}, "LEVEL UP! +1 SP", GOLD, true);
        SpawnBurst({slot.pos.x, slot.pos.y + 1.2f, slot.pos.z}, GOLD, 22, 9.0f, 0.18f);
    }
}

void CombatSystem::ApplyDamageToEnemy(PartySession& party, int attackerSlot, EnemyUnit& r,
                                      float dmg, float postureDmg, bool isRiposte,
                                      bool isHeavy, bool isSpell) {
    if (r.state == EnemyState::Dead) return;
    auto& hs = heroStates_[static_cast<size_t>(attackerSlot)];
    const auto& attacker = party.Slots()[static_cast<size_t>(attackerSlot)];
    const SkillBonuses sb = hs.skillTree.ComputeBonuses();
    const WeaponDef& w = GetWeaponDef(hs.weaponId);

    // Ironhide Shield-Brute frontal tower shield mitigation!
    if (!isRiposte && EnemyAI::CheckShieldBruteBlock(r, ToVec3(attacker.pos), isHeavy, isSpell)) {
        const float chipDmg = dmg * 0.15f;
        r.hp -= chipDmg;
        r.posture -= postureDmg * 0.25f;
        PushPopup({r.pos.x, r.pos.y + 2.3f, r.pos.z}, "SHIELD BLOCK!", {192, 206, 224, 255}, false);
        SpawnBurst({r.pos.x, r.pos.y + 1.3f, r.pos.z}, {224, 232, 245, 255}, 12, 8.0f, 0.14f);
        hitstopTimer_ = std::max(hitstopTimer_, IMPACT_HITSTOP_SEC * 0.6f);
        return;
    }

    float mult = sb.meleeDamageMult * hs.weaponForgeDmgMult;
    if (hs.tempoBuffTimer > 0.0f) mult *= 1.22f;
    if (hs.counterCastBonusTimer > 0.0f) {
        mult *= (1.0f + sb.counterCastBonus);
        hs.counterCastBonusTimer = 0.0f;
    }
    const bool isCrit = isRiposte || rng_.Chance(GetHeroClassDef(attacker.classId).critChance + w.critBonus);
    if (isRiposte) mult *= (2.4f + sb.riposteDamageMult);
    else if (isCrit) mult *= 1.5f;

    const float finalDmg = dmg * mult;
    r.hp -= finalDmg;
    r.posture -= postureDmg * sb.postureDamageMult * hs.weaponForgePostureMult;
    r.rig.TriggerFlash(isRiposte ? GOLD : WHITE, isRiposte ? 0.22f : 0.12f);

    const Color col = isRiposte ? GOLD : (isCrit ? Color{255, 178, 68, 255} : WHITE);
    PushPopup({r.pos.x, r.pos.y + 2.2f, r.pos.z},
              isRiposte ? ("RIPOSTE! " + std::to_string(static_cast<int>(finalDmg)))
                        : (std::to_string(static_cast<int>(finalDmg)) + (isCrit ? "!" : "")),
              col, isRiposte || isCrit);
    SpawnBurst({r.pos.x, r.pos.y + 1.2f, r.pos.z}, isRiposte ? GOLD : w.trailCore, isRiposte ? 24 : 10, isRiposte ? 10.5f : 6.5f);

    // Crisp 40ms impact hitstop
    hitstopTimer_ = std::max(hitstopTimer_, IMPACT_HITSTOP_SEC);

    // Warlord Malakor Phase 2 transition (< 50% HP)
    if (EnemyAI::CheckMalakorPhaseTransition(r)) {
        runes_.push_back({{r.pos.x, r.pos.y + 0.18f, r.pos.z}, 11.0f, 0.0f, 1.25f, {255, 92, 24, 240}, 0});
        SpawnBurst({r.pos.x, r.pos.y + 2.0f, r.pos.z}, {255, 118, 28, 255}, 34, 14.0f, 0.26f);
        PushPopup({r.pos.x, r.pos.y + 4.4f, r.pos.z}, "PHASE 2: EMBER FURY!", {255, 108, 32, 255}, true);
    }

    if (isRiposte) {
        r.posture = r.maxPosture;
        r.state = EnemyState::Recover;
        r.stateTimer = 0.55f;
        hs.riposteReadyTimer = 0.0f;
        hs.riposteTargetId = -1;
    } else if (r.hp > 0.0f && r.posture <= 0.0f && r.state != EnemyState::Staggered) {
        r.posture = 0.0f;
        r.state = EnemyState::Staggered;
        r.telegraph = TelegraphKind::None;
        r.stateTimer = 0.0f;
        PushPopup({r.pos.x, r.pos.y + 2.6f, r.pos.z}, "STAGGERED! [LMB]", {255, 224, 82, 255}, true);
        SpawnBurst({r.pos.x, r.pos.y + 1.3f, r.pos.z}, {255, 224, 82, 255}, 18, 8.5f, 0.18f);
    }

    if (r.hp <= 0.0f) {
        r.hp = 0.0f;
        r.state = EnemyState::Dead;
        r.telegraph = TelegraphKind::None;
        const int xp = GetEnemyArchetype(r.tier).xpReward;
        for (int i = 0; i < 4; ++i) {
            if (party.Slots()[static_cast<size_t>(i)].mode != PartySlotMode::Open) {
                GrantXp(party, i, xp);
            }
        }
        if (onEnemyKilled_) onEnemyKilled_(r.tier);
    }
}

void CombatSystem::ResolveIncomingHitOnHero(PartySession& party, int heroSlot, EnemyUnit* attacker,
                                            float damage, bool unblockable, bool isProjectile) {
    if (heroSlot < 0 || heroSlot >= 4) return;
    PartyMemberSlot& hero = party.SlotsMutable()[static_cast<size_t>(heroSlot)];
    HeroCombatState& hs = heroStates_[static_cast<size_t>(heroSlot)];
    const SkillBonuses sb = hs.skillTree.ComputeBonuses();

    // 1. Dodge-Roll i-frames (evades BOTH Amber & Crimson unblockable slams!)
    if (hero.dodgeTimer > (DODGE_ROLL_DURATION - DODGE_IFRAME_SEC)) {
        PushPopup({hero.pos.x, hero.pos.y + 2.0f, hero.pos.z}, "EVADE!", {148, 232, 255, 255});
        return;
    }

    // 2. Crimson Unblockable Slam bypasses Block & Parry completely!
    if (!unblockable) {
        // First 0.18s RMB tap window = TIMED PARRY
        if (hs.parryWindowTimer > 0.0f) {
            hitstopTimer_ = IMPACT_HITSTOP_SEC;
            slowMoTimer_  = PARRY_SLOWMO_DURATION;
            hs.riposteReadyTimer = RIPOSTE_WINDOW_SEC;
            hs.riposteTargetId = attacker ? attacker->id : -1;
            if (sb.parryManaRestore > 0.0f) {
                hero.mana = std::min(hero.maxMana + sb.maxManaBonus, hero.mana + sb.parryManaRestore);
                hs.counterCastBonusTimer = 3.5f;
            }
            hero.stamina = std::min(hero.maxStamina, hero.stamina + 20.0f);

            runes_.push_back({{hero.pos.x, hero.pos.y + 0.15f, hero.pos.z}, 3.4f, 0.0f, 0.45f, {255, 224, 98, 240}, 4});
            SpawnBurst({hero.pos.x, hero.pos.y + 1.25f, hero.pos.z}, {255, 234, 118, 255}, 26, 11.0f, 0.18f);
            PushPopup({hero.pos.x, hero.pos.y + 2.3f, hero.pos.z}, "PARRY! [LMB RIPOSTE]", GOLD, true);

            if (attacker && !isProjectile) {
                attacker->posture -= attacker->maxPosture * 0.72f + 24.0f;
                attacker->rig.TriggerFlash(GOLD, 0.22f);
                if (attacker->posture <= 0.0f) {
                    attacker->posture = 0.0f;
                    attacker->state = EnemyState::Staggered;
                    attacker->telegraph = TelegraphKind::None;
                    attacker->stateTimer = 0.0f;
                    PushPopup({attacker->pos.x, attacker->pos.y + 2.5f, attacker->pos.z}, "POSTURE BROKEN!", GOLD, true);
                } else {
                    attacker->state = EnemyState::Recover;
                    attacker->stateTimer = 0.0f;
                }
            }
            return;
        }

        // Sustained Hold = Active Block / Arcane Ward
        if (hs.blocking && hs.guardBreakTimer <= 0.0f) {
            const bool isCaster = (hero.classId == 3 || hero.classId == 4 || hero.classId == 5);
            const float cost = (damage * 1.15f) / sb.guardStabilityMult;
            if (isCaster) {
                hero.mana -= cost;
                if (hero.mana <= 0.0f) { hero.mana = 0.0f; hs.guardBreakTimer = GUARD_BREAK_DURATION; }
            } else {
                hero.stamina -= cost;
                if (hero.stamina <= 0.0f) { hero.stamina = 0.0f; hs.guardBreakTimer = GUARD_BREAK_DURATION; }
            }
            const float chip = damage * (hs.guardBreakTimer > 0.0f ? 0.55f : 0.18f);
            hero.hp = std::max(10.0f, hero.hp - chip);
            PushPopup({hero.pos.x, hero.pos.y + 1.9f, hero.pos.z},
                      hs.guardBreakTimer > 0.0f ? "GUARD BROKEN!" : (isCaster ? "WARD" : "BLOCK"),
                      hs.guardBreakTimer > 0.0f ? RED : Color{148, 214, 255, 255}, hs.guardBreakTimer > 0.0f);
            SpawnBurst({hero.pos.x, hero.pos.y + 1.2f, hero.pos.z}, {148, 214, 255, 255}, 10, 5.5f);
            return;
        }
    }

    // Direct hit
    float taken = damage * (hs.bulwarkBuffTimer > 0.0f ? 0.60f : 1.0f);
    hero.hp = std::max(10.0f, hero.hp - taken);
    hero.flinchTimer = 0.28f;
    PushPopup({hero.pos.x, hero.pos.y + 2.0f, hero.pos.z},
              (unblockable ? "SLAM -" : "-") + std::to_string(static_cast<int>(taken)),
              unblockable ? Color{255, 76, 56, 255} : Color{255, 132, 118, 255}, unblockable);
    SpawnBurst({hero.pos.x, hero.pos.y + 1.2f, hero.pos.z}, {255, 86, 62, 255}, 12, 6.5f);
}

void CombatSystem::TriggerAttack(PartySession& party, int slotIdx, bool heavy, ChibiRigState& rig) {
    PartyMemberSlot& hero = party.SlotsMutable()[static_cast<size_t>(slotIdx)];
    HeroCombatState& hs = heroStates_[static_cast<size_t>(slotIdx)];
    if (hs.attackTimer > 0.0f || hs.guardBreakTimer > 0.0f || hero.dodgeTimer > 0.0f) return;

    const int ripId = FindRiposteTargetId(hero);
    if (ripId >= 0 && (hs.riposteReadyTimer > 0.0f || !heavy)) {
        for (auto& r : raiders_) {
            if (r.id == ripId && r.state == EnemyState::Staggered) {
                hero.yaw = std::atan2(r.pos.x - hero.pos.x, r.pos.z - hero.pos.z);
                const WeaponDef& w = GetWeaponDef(hs.weaponId);
                ApplyDamageToEnemy(party, slotIdx, r, w.baseDamage, 0.0f, true, true, false);
                rig.SetAnimState(ChibiAnimState::Riposte);
                hs.attackTimer = 0.36f;
                hs.attackDuration = 0.36f;
                hs.hitApplied = true;
                return;
            }
        }
    }

    const WeaponDef& w = GetWeaponDef(hs.weaponId);
    if (heavy) {
        hs.comboStep = 3;
        hs.heavySwing = true;
    } else {
        hs.comboStep = (hs.comboWindowTimer > 0.0f) ? ((hs.comboStep + 1) % 3) : 0;
        hs.heavySwing = false;
    }

    const float spdMult = (hs.tempoBuffTimer > 0.0f ? 1.22f : 1.0f) * w.swingSpeed;
    hs.attackDuration = w.comboDurations[static_cast<size_t>(hs.comboStep)] / std::max(0.6f, spdMult);
    hs.attackTimer = hs.attackDuration;
    hs.comboWindowTimer = COMBO_RESET_WINDOW;
    hs.hitApplied = false;

    const ChibiAnimState anim = heavy ? ChibiAnimState::ComboHeavy
        : (hs.comboStep == 0 ? ChibiAnimState::ComboLight1
          : (hs.comboStep == 1 ? ChibiAnimState::ComboLight2 : ChibiAnimState::ComboLight3));
    rig.SetAnimState(anim);

    if (w.category == WeaponCategory::MeleeLight || w.category == WeaponCategory::MeleeHeavy) {
        hero.pos.x += std::sin(hero.yaw) * (heavy ? 0.85f : 0.48f);
        hero.pos.z += std::cos(hero.yaw) * (heavy ? 0.85f : 0.48f);
    }
}

void CombatSystem::CastClassSkill(PartySession& party, int slotIdx, int skillIdx, ChibiRigState& rig) {
    PartyMemberSlot& hero = party.SlotsMutable()[static_cast<size_t>(slotIdx)];
    HeroCombatState& hs = heroStates_[static_cast<size_t>(slotIdx)];
    if (skillIdx < 0 || skillIdx >= 4 || hs.skillCooldowns[static_cast<size_t>(skillIdx)] > 0.0f) return;

    const SkillBonuses sb = hs.skillTree.ComputeBonuses();
    const float manaCost = 14.0f + static_cast<float>(skillIdx) * 4.0f;
    if (hero.mana < manaCost) return;

    hero.mana -= manaCost;
    hs.skillCooldowns[static_cast<size_t>(skillIdx)] = 3.2f + static_cast<float>(skillIdx) * 1.6f;
    rig.SetAnimState(ChibiAnimState::SpellCast);

    const float fwdX = std::sin(hero.yaw);
    const float fwdZ = std::cos(hero.yaw);
    const HeroClassId cls = static_cast<HeroClassId>(hero.classId);

    auto fireProj = [&](float speed, float dmg, float posDmg, bool homing, bool pierce, Color col, float rad = 0.46f) {
        CombatProjectile p{};
        p.pos = {hero.pos.x + fwdX * 0.9f, hero.pos.y + 1.2f, hero.pos.z + fwdZ * 0.9f};
        p.vel = {fwdX * speed, 0.0f, fwdZ * speed};
        p.radius = rad;
        p.damage = dmg * sb.spellPowerMult;
        p.postureDmg = posDmg;
        p.fromPlayer = true;
        p.ownerSlot = slotIdx;
        p.homing = homing;
        p.piercing = pierce;
        p.color = col;
        projectiles_.push_back(p);
    };

    switch (cls) {
        case HeroClassId::VanguardKnight:
            if (skillIdx <= 1) {
                hero.pos.x += fwdX * 4.2f; hero.pos.z += fwdZ * 4.2f;
                for (auto& r : raiders_) {
                    if (r.state != EnemyState::Dead && Dist2D(hero.pos.x, hero.pos.z, r.pos.x, r.pos.z) < 4.2f * sb.aoeRadiusMult) {
                        ApplyDamageToEnemy(party, slotIdx, r, 38.0f, 48.0f, false, true, true);
                    }
                }
                runes_.push_back({{hero.pos.x, hero.pos.y + 0.1f, hero.pos.z}, 3.6f * sb.aoeRadiusMult, 0.0f, 0.55f, {118, 206, 255, 220}, 0});
                PushPopup({hero.pos.x, hero.pos.y + 2.2f, hero.pos.z}, "SHIELD CHARGE!", {148, 224, 255, 255}, true);
            } else {
                hs.bulwarkBuffTimer = 6.0f;
                for (auto& r : raiders_) {
                    if (Dist2D(hero.pos.x, hero.pos.z, r.pos.x, r.pos.z) < 30.0f) {
                        r.tauntedBySlot = slotIdx;
                        r.tauntTimer = 6.0f;
                    }
                }
                runes_.push_back({{hero.pos.x, hero.pos.y + 0.1f, hero.pos.z}, 7.5f * sb.aoeRadiusMult, 0.0f, 0.75f, GOLD, 0});
                PushPopup({hero.pos.x, hero.pos.y + 2.2f, hero.pos.z}, "BULWARK TAUNT!", GOLD, true);
            }
            break;

        case HeroClassId::DuelistStriker:
            if (skillIdx <= 1) {
                for (auto& r : raiders_) {
                    if (r.state != EnemyState::Dead && Dist2D(hero.pos.x, hero.pos.z, r.pos.x, r.pos.z) < 4.4f * sb.aoeRadiusMult) {
                        ApplyDamageToEnemy(party, slotIdx, r, 42.0f, 34.0f, false, true, true);
                    }
                }
                runes_.push_back({{hero.pos.x, hero.pos.y + 0.15f, hero.pos.z}, 4.2f * sb.aoeRadiusMult, 0.0f, 0.45f, {255, 96, 86, 230}, 0});
                PushPopup({hero.pos.x, hero.pos.y + 2.2f, hero.pos.z}, "WHIRLWIND!", {255, 118, 92, 255}, true);
            } else {
                hero.pos.x += fwdX * 5.8f; hero.pos.z += fwdZ * 5.8f;
                hero.dodgeTimer = DODGE_ROLL_DURATION;
                SpawnBurst({hero.pos.x, hero.pos.y + 1.1f, hero.pos.z}, {255, 76, 86, 255}, 16, 7.0f);
                PushPopup({hero.pos.x, hero.pos.y + 2.2f, hero.pos.z}, "SHADOW STEP!", {255, 138, 138, 255}, true);
            }
            break;

        case HeroClassId::ForestRanger:
            if (skillIdx <= 1) {
                fireProj(28.0f, 40.0f, 26.0f, false, true, {148, 255, 138, 255}, 0.50f);
                PushPopup({hero.pos.x, hero.pos.y + 2.2f, hero.pos.z}, "PIERCING VOLLEY!", {148, 255, 138, 255});
            } else {
                const Vector3 snare = {hero.pos.x + fwdX * 4.5f, hero.pos.y + 0.1f, hero.pos.z + fwdZ * 4.5f};
                runes_.push_back({snare, 4.5f * sb.aoeRadiusMult, 0.0f, 2.2f, {168, 224, 96, 220}, 2});
                for (auto& r : raiders_) {
                    if (Dist2D(snare.x, snare.z, r.pos.x, r.pos.z) < 4.5f * sb.aoeRadiusMult) {
                        r.slowTimer = 3.5f;
                        ApplyDamageToEnemy(party, slotIdx, r, 24.0f, 22.0f, false, false, true);
                    }
                }
                PushPopup({hero.pos.x, hero.pos.y + 2.2f, hero.pos.z}, "CALTROP SNARE!", {182, 232, 112, 255});
            }
            break;

        case HeroClassId::ElementalArcanist:
            if (skillIdx <= 1) {
                fireProj(22.0f, 44.0f, 28.0f, true, false, {96, 236, 255, 255}, 0.58f);
                PushPopup({hero.pos.x, hero.pos.y + 2.2f, hero.pos.z}, "ARCANE BOLT!", {96, 236, 255, 255});
            } else {
                const float rad = 6.4f * sb.aoeRadiusMult;
                runes_.push_back({{hero.pos.x, hero.pos.y + 0.15f, hero.pos.z}, rad, 0.0f, 0.72f, {255, 118, 36, 240}, 0});
                SpawnBurst({hero.pos.x, hero.pos.y + 1.1f, hero.pos.z}, {255, 128, 36, 255}, 24, 10.0f, 0.2f);
                for (auto& r : raiders_) {
                    if (r.state != EnemyState::Dead && Dist2D(hero.pos.x, hero.pos.z, r.pos.x, r.pos.z) <= rad) {
                        ApplyDamageToEnemy(party, slotIdx, r, 54.0f * sb.drakeBreathDmgMult, 42.0f, false, true, true);
                    }
                }
                PushPopup({hero.pos.x, hero.pos.y + 2.2f, hero.pos.z}, "CINDER NOVA!", {255, 148, 42, 255}, true);
            }
            break;

        case HeroClassId::SunCleric:
            if (skillIdx <= 1) {
                const float heal = 52.0f * sb.healPowerMult;
                for (auto& ally : party.SlotsMutable()) {
                    if (ally.mode == PartySlotMode::Open) continue;
                    ally.hp = std::min(ally.maxHp, ally.hp + heal);
                    PushPopup({ally.pos.x, ally.pos.y + 2.2f, ally.pos.z},
                              "+" + std::to_string(static_cast<int>(heal)) + " HP", {98, 250, 178, 255}, true);
                }
                runes_.push_back({{hero.pos.x, hero.pos.y + 0.12f, hero.pos.z}, 7.0f * sb.aoeRadiusMult, 0.0f, 1.1f, {255, 224, 96, 235}, 0});
            } else {
                Vector3 tgt = {hero.pos.x + fwdX * 6.0f, hero.pos.y + 0.1f, hero.pos.z + fwdZ * 6.0f};
                for (auto& r : raiders_) {
                    if (r.state != EnemyState::Dead && Dist2D(hero.pos.x, hero.pos.z, r.pos.x, r.pos.z) < 28.0f) {
                        tgt = r.pos; break;
                    }
                }
                runes_.push_back({tgt, 3.6f * sb.aoeRadiusMult, 0.0f, 0.9f, {255, 236, 128, 245}, 1});
                for (auto& r : raiders_) {
                    if (r.state != EnemyState::Dead && Dist2D(tgt.x, tgt.z, r.pos.x, r.pos.z) <= 3.8f * sb.aoeRadiusMult) {
                        ApplyDamageToEnemy(party, slotIdx, r, 48.0f, 44.0f, false, true, true);
                    }
                }
                PushPopup({tgt.x, tgt.y + 2.6f, tgt.z}, "SUNBEAM SMITE!", GOLD, true);
            }
            break;

        case HeroClassId::SkaldBard:
            if (skillIdx <= 1) {
                for (int i = 0; i < 4; ++i) {
                    if (party.Slots()[static_cast<size_t>(i)].mode != PartySlotMode::Open) {
                        heroStates_[static_cast<size_t>(i)].tempoBuffTimer = 7.5f;
                    }
                }
                runes_.push_back({{hero.pos.x, hero.pos.y + 0.14f, hero.pos.z}, 7.2f * sb.aoeRadiusMult, 0.0f, 0.9f, {112, 248, 224, 235}, 0});
                PushPopup({hero.pos.x, hero.pos.y + 2.2f, hero.pos.z}, "VALOR TEMPO!", {112, 248, 224, 255}, true);
            } else {
                const float rad = 5.4f * sb.aoeRadiusMult;
                runes_.push_back({{hero.pos.x, hero.pos.y + 0.14f, hero.pos.z}, rad, 0.0f, 0.65f, {118, 232, 255, 230}, 0});
                for (auto& r : raiders_) {
                    if (r.state != EnemyState::Dead && Dist2D(hero.pos.x, hero.pos.z, r.pos.x, r.pos.z) <= rad) {
                        ApplyDamageToEnemy(party, slotIdx, r, 38.0f, 52.0f, false, true, true);
                    }
                }
                PushPopup({hero.pos.x, hero.pos.y + 2.2f, hero.pos.z}, "DISSONANT CHORD!", {148, 245, 255, 255}, true);
            }
            break;
    }
}

void CombatSystem::RunAICompanionCombat(PartySession& party, int slotIdx, ChibiRigState& rig, float dt) {
    (void)dt;
    if (raiders_.empty()) return;
    PartyMemberSlot& self = party.SlotsMutable()[static_cast<size_t>(slotIdx)];
    HeroCombatState& hs = heroStates_[static_cast<size_t>(slotIdx)];

    if (static_cast<HeroClassId>(self.classId) == HeroClassId::SunCleric && hs.skillCooldowns[0] <= 0.0f) {
        for (const auto& ally : party.Slots()) {
            if (ally.mode != PartySlotMode::Open && ally.hp < ally.maxHp * 0.70f) {
                CastClassSkill(party, slotIdx, 0, rig);
                return;
            }
        }
    }

    EnemyUnit* tgt = nullptr;
    float bestD = 24.0f;
    for (auto& r : raiders_) {
        if (r.state == EnemyState::Dead) continue;
        const float d = Dist2D(self.pos.x, self.pos.z, r.pos.x, r.pos.z);
        if (d < bestD) { bestD = d; tgt = &r; }
    }
    if (!tgt) return;

    self.yaw = std::atan2(tgt->pos.x - self.pos.x, tgt->pos.z - self.pos.z);
    const HeroClassId cls = static_cast<HeroClassId>(self.classId);

    if (cls == HeroClassId::VanguardKnight && hs.skillCooldowns[2] <= 0.0f && bestD < 8.5f) {
        CastClassSkill(party, slotIdx, 2, rig);
    } else if ((cls == HeroClassId::ForestRanger || cls == HeroClassId::ElementalArcanist) && bestD < 18.0f && hs.skillCooldowns[0] <= 0.0f) {
        CastClassSkill(party, slotIdx, 0, rig);
    } else if (bestD < 3.6f && hs.attackTimer <= 0.0f) {
        TriggerAttack(party, slotIdx, false, rig);
    }
}

void CombatSystem::UpdateEnemies(PartySession& party, const std::function<float(float, float)>& heightFn, float globalTime, float dt) {
    const Vector3 p0 = ToVec3(party.Slots()[0].pos);

    EnemyAiCallbacks cb;
    cb.onMeleeHitHero = [this, &party](EnemyUnit& atk, int slot, float dmg, bool unblk) {
        ResolveIncomingHitOnHero(party, slot, &atk, dmg, unblk, false);
    };
    cb.onFireBolt = [this](EnemyUnit&, Vector3 orig, Vector3 dir, float spd, float dmg, bool unblk) {
        CombatProjectile ep{};
        ep.pos = orig;
        ep.vel = {dir.x * spd, 0.0f, dir.z * spd};
        ep.radius = 0.48f;
        ep.damage = dmg;
        ep.fromPlayer = false;
        ep.unblockable = unblk;
        ep.color = {255, 138, 42, 255};
        projectiles_.push_back(ep);
    };
    cb.onQueueAoePillar = [this](Vector3 tgt, float rad, float delay, float dmg, Color col) {
        pendingAoes_.push_back({tgt, rad, delay, delay, dmg, col});
        runes_.push_back({{tgt.x, tgt.y + 0.12f, tgt.z}, rad, 0.0f, delay, col, 0});
    };
    cb.onEnrageAllies = [this](Vector3 center, float rad) {
        for (auto& ally : raiders_) {
            if (ally.state != EnemyState::Dead && Dist2D(center.x, center.z, ally.pos.x, ally.pos.z) <= rad) {
                ally.enraged = true;
                ally.enrageTimer = 6.5f;
            }
        }
        SpawnBurst(center, {255, 68, 178, 255}, 18, 9.0f, 0.18f);
    };
    cb.onPopup = [this](Vector3 pos, const std::string& txt, Color col, bool big) {
        PushPopup(pos, txt, col, big);
    };
    cb.onBurst = [this](Vector3 pos, Color col, int n) {
        SpawnBurst(pos, col, n, 8.0f, 0.16f);
    };

    for (auto& r : raiders_) {
        if (r.state == EnemyState::Dead) continue;
        // Stream simulation: only tick enemies within ENEMY_STREAM_RADIUS (or training squad / boss)
        const float distPlayer = Dist2D(p0.x, p0.z, r.pos.x, r.pos.z);
        if (r.campId != -1 && !r.isBoss && distPlayer > ENEMY_STREAM_RADIUS) continue;
        if (r.isBoss && distPlayer > 140.0f) continue;

        int tgtSlot = 0;
        if (r.tauntedBySlot >= 0 && party.Slots()[static_cast<size_t>(r.tauntedBySlot)].mode != PartySlotMode::Open) {
            tgtSlot = r.tauntedBySlot;
        }
        const Vector3 tgtPos = ToVec3(party.Slots()[static_cast<size_t>(tgtSlot)].pos);
        EnemyAI::UpdateEnemy(r, raiders_, tgtSlot, tgtPos, distPlayer < 65.0f, heightFn, cb, globalTime, dt);
    }
}

void CombatSystem::UpdatePendingAoes(PartySession& party, float dt) {
    for (size_t i = 0; i < pendingAoes_.size();) {
        auto& a = pendingAoes_[i];
        a.timer -= dt;
        if (a.timer <= 0.0f) {
            // Detonate flame pillar!
            runes_.push_back({{a.pos.x, a.pos.y + 0.12f, a.pos.z}, a.radius, 0.0f, 0.55f, a.color, 1});
            SpawnBurst({a.pos.x, a.pos.y + 0.8f, a.pos.z}, a.color, 20, 10.0f, 0.22f);
            for (int s = 0; s < 4; ++s) {
                const auto& h = party.Slots()[static_cast<size_t>(s)];
                if (h.mode == PartySlotMode::Open) continue;
                if (Dist2D(a.pos.x, a.pos.z, h.pos.x, h.pos.z) <= a.radius) {
                    ResolveIncomingHitOnHero(party, s, nullptr, a.damage, true, true);
                }
            }
            pendingAoes_.erase(pendingAoes_.begin() + static_cast<long>(i));
        } else {
            ++i;
        }
    }
}

void CombatSystem::UpdateVfx(float dt) {
    for (size_t i = 0; i < particles_.size();) {
        auto& p = particles_[i];
        p.life -= dt; p.vel.y -= 16.0f * dt;
        p.pos = MulAdd(p.pos, p.vel, dt);
        if (p.life <= 0.0f) particles_.erase(particles_.begin() + static_cast<long>(i));
        else ++i;
    }
    for (size_t i = 0; i < runes_.size();) {
        auto& rn = runes_[i];
        rn.age += dt;
        if (rn.age >= rn.maxAge) runes_.erase(runes_.begin() + static_cast<long>(i));
        else ++i;
    }
    for (size_t i = 0; i < popups_.size();) {
        auto& fp = popups_[i];
        fp.age += dt; fp.worldPos.y += dt * 1.15f;
        if (fp.age >= fp.lifetime) popups_.erase(popups_.begin() + static_cast<long>(i));
        else ++i;
    }
}

float CombatSystem::Step(PartySession& party,
                         const CombatInput& localCombat,
                         std::array<ChibiRigState, 4>& partyRigs,
                         const std::function<float(float, float)>& heightFn,
                         float globalTime,
                         float dt) {
    UpdateVfx(dt);

    if (hitstopTimer_ > 0.0f) {
        hitstopTimer_ = std::max(0.0f, hitstopTimer_ - dt);
        return 0.0f;
    }

    float scale = 1.0f;
    if (slowMoTimer_ > 0.0f) {
        slowMoTimer_ = std::max(0.0f, slowMoTimer_ - dt);
        scale = PARRY_SLOWMO_SCALE;
    }
    const float sdt = dt * scale;

    for (int i = 0; i < 4; ++i) {
        const auto& slot = party.Slots()[static_cast<size_t>(i)];
        if (slot.mode == PartySlotMode::Open) continue;
        auto& hs = heroStates_[static_cast<size_t>(i)];

        if (hs.comboWindowTimer > 0.0f) hs.comboWindowTimer = std::max(0.0f, hs.comboWindowTimer - sdt);
        if (hs.parryWindowTimer > 0.0f) hs.parryWindowTimer = std::max(0.0f, hs.parryWindowTimer - dt);
        if (hs.guardBreakTimer > 0.0f)  hs.guardBreakTimer  = std::max(0.0f, hs.guardBreakTimer - sdt);
        if (hs.riposteReadyTimer > 0.0f) hs.riposteReadyTimer = std::max(0.0f, hs.riposteReadyTimer - sdt);
        if (hs.counterCastBonusTimer > 0.0f) hs.counterCastBonusTimer = std::max(0.0f, hs.counterCastBonusTimer - sdt);
        if (hs.tempoBuffTimer > 0.0f)   hs.tempoBuffTimer   = std::max(0.0f, hs.tempoBuffTimer - sdt);
        if (hs.bulwarkBuffTimer > 0.0f) hs.bulwarkBuffTimer = std::max(0.0f, hs.bulwarkBuffTimer - sdt);
        for (float& cd : hs.skillCooldowns) cd = std::max(0.0f, cd - sdt);

        if (i == 0) {
            const SkillBonuses sb = hs.skillTree.ComputeBonuses();
            if (localCombat.parryTapPressed || (localCombat.blockHeld && !hs.prevBlockHeld)) {
                hs.parryWindowTimer = TIMED_PARRY_WINDOW + sb.parryWindowBonus;
                partyRigs[0].SetAnimState(ChibiAnimState::Parry);
            }
            hs.blocking = localCombat.blockHeld && hs.guardBreakTimer <= 0.0f;
            hs.prevBlockHeld = localCombat.blockHeld;

            if (localCombat.heavyAttackPressed) TriggerAttack(party, 0, true, partyRigs[0]);
            else if (localCombat.lightAttackPressed) TriggerAttack(party, 0, false, partyRigs[0]);
            for (int sk = 0; sk < 4; ++sk) {
                if (localCombat.skillPressed[static_cast<size_t>(sk)]) {
                    CastClassSkill(party, 0, sk, partyRigs[0]);
                }
            }
        } else if (slot.mode == PartySlotMode::AICompanion) {
            RunAICompanionCombat(party, i, partyRigs[static_cast<size_t>(i)], sdt);
        }

        if (hs.attackTimer > 0.0f) {
            hs.attackTimer = std::max(0.0f, hs.attackTimer - sdt);
            if (!hs.hitApplied && hs.attackTimer < hs.attackDuration * 0.58f) {
                hs.hitApplied = true;
                const WeaponDef& w = GetWeaponDef(hs.weaponId);
                if (w.category == WeaponCategory::Ranged || w.category == WeaponCategory::Magic) {
                    CombatProjectile p{};
                    p.pos = {slot.pos.x + std::sin(slot.yaw) * 0.8f, slot.pos.y + 1.2f, slot.pos.z + std::cos(slot.yaw) * 0.8f};
                    p.vel = {std::sin(slot.yaw) * 26.0f, 0.0f, std::cos(slot.yaw) * 26.0f};
                    p.radius = 0.55f;
                    p.damage = w.baseDamage * w.comboDmgMult[static_cast<size_t>(hs.comboStep)];
                    p.postureDmg = w.postureDamage * w.comboPostureMult[static_cast<size_t>(hs.comboStep)];
                    p.fromPlayer = true;
                    p.ownerSlot = i;
                    p.homing = (w.id == WeaponId::CrystalStaff);
                    p.color = w.trailCore;
                    projectiles_.push_back(p);
                } else {
                    const float dmg = w.baseDamage * w.comboDmgMult[static_cast<size_t>(hs.comboStep)];
                    const float pdmg = w.postureDamage * w.comboPostureMult[static_cast<size_t>(hs.comboStep)];
                    for (auto& r : raiders_) {
                        if (r.state == EnemyState::Dead) continue;
                        const float d = Dist2D(slot.pos.x, slot.pos.z, r.pos.x, r.pos.z);
                        if (d <= w.reach + w.capsuleRadius + (r.scale - 1.0f) * 1.2f) {
                            ApplyDamageToEnemy(party, i, r, dmg, pdmg, false, hs.heavySwing, false);
                        }
                    }
                }
            }
        }
    }

    UpdateEnemies(party, heightFn, globalTime, sdt);
    UpdatePendingAoes(party, sdt);

    for (size_t i = 0; i < projectiles_.size();) {
        auto& p = projectiles_[i];
        p.life -= sdt;
        if (p.homing && p.fromPlayer) {
            for (const auto& r : raiders_) {
                if (r.state == EnemyState::Dead) continue;
                const Vector3 toR = SafeNormalize({r.pos.x - p.pos.x, (r.pos.y + 1.1f) - p.pos.y, r.pos.z - p.pos.z});
                p.vel = Vector3Scale(SafeNormalize(Vector3Lerp(SafeNormalize(p.vel), toR, sdt * 6.5f)), 24.0f);
                break;
            }
        }
        p.pos = MulAdd(p.pos, p.vel, sdt);

        bool remove = (p.life <= 0.0f);
        if (!remove && p.fromPlayer) {
            for (auto& r : raiders_) {
                if (r.state == EnemyState::Dead) continue;
                if (Dist2D(p.pos.x, p.pos.z, r.pos.x, r.pos.z) <= p.radius + 0.9f * r.scale) {
                    ApplyDamageToEnemy(party, p.ownerSlot, r, p.damage, p.postureDmg, false, false, true);
                    if (!p.piercing) { remove = true; break; }
                }
            }
        } else if (!remove && !p.fromPlayer) {
            const auto& h = party.Slots()[0];
            if (Dist2D(p.pos.x, p.pos.z, h.pos.x, h.pos.z) <= p.radius + 0.7f) {
                ResolveIncomingHitOnHero(party, 0, nullptr, p.damage, p.unblockable, true);
                remove = true;
            }
        }
        if (remove) projectiles_.erase(projectiles_.begin() + static_cast<long>(i));
        else ++i;
    }

    return scale;
}

} // namespace ec
