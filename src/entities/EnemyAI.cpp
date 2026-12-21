#include "entities/EnemyAI.hpp"

#include <array>
#include <cmath>

namespace ec {

namespace {

constexpr std::array<EnemyArchetypeSpec, static_cast<size_t>(AshfangTier::Count)> kArchetypes{{
    {AshfangTier::RaiderScout,         "Ashfang Raider Scout",   125.0f,  65.0f, 5.8f,  2.55f, 16.0f,  45,  3, 1.00f, false, false, false},
    {AshfangTier::CinderbowMarksman,   "Cinderbow Marksman",     110.0f,  58.0f, 4.4f, 17.50f, 18.0f,  55,  5, 1.00f, true,  false, false},
    {AshfangTier::IronhideShieldBrute, "Ironhide Shield-Brute",  255.0f, 120.0f, 4.0f,  3.10f, 24.0f,  95,  8, 1.16f, false, true,  false},
    {AshfangTier::HexPyreCultist,      "Hex-Pyre Cultist",       165.0f,  72.0f, 4.2f, 15.00f, 28.0f, 110, 10, 1.04f, true,  false, false},
    {AshfangTier::DreadBoarOutrider,   "Dread-Boar Outrider",    310.0f, 130.0f, 6.8f,  4.20f, 30.0f, 150, 12, 1.24f, false, false, false},
    {AshfangTier::WarlordMalakor,      "Warlord Malakor",       1150.0f, 220.0f, 5.1f,  4.80f, 38.0f, 800, 18, 1.65f, false, false, true}
}};

} // namespace

const EnemyArchetypeSpec& GetEnemyArchetype(AshfangTier tier) {
    const size_t idx = static_cast<size_t>(tier);
    return kArchetypes[(idx < kArchetypes.size()) ? idx : 0];
}

namespace EnemyAI {

EnemyUnit CreateEnemy(int id, int campId, AshfangTier tier, Vector3 pos, float yaw) {
    const EnemyArchetypeSpec& spec = GetEnemyArchetype(tier);
    EnemyUnit e;
    e.id = id;
    e.campId = campId;
    e.tier = tier;
    e.isRanged = spec.isRanged;
    e.hasTowerShield = spec.hasTowerShield;
    e.isBoss = spec.isBoss;
    e.name = spec.name;
    e.homePos = pos;
    e.pos = pos;
    e.yaw = yaw;
    e.scale = spec.scale;
    e.hp = spec.maxHp;
    e.maxHp = spec.maxHp;
    e.posture = spec.maxPosture;
    e.maxPosture = spec.maxPosture;
    e.level = spec.level;
    e.shieldRaised = spec.hasTowerShield;
    e.attackCooldown = 0.65f + static_cast<float>(id % 3) * 0.25f;
    e.aoeCooldown = 2.8f;
    e.enrageCooldown = 7.5f;
    e.rig.SetAnimState(ChibiAnimState::Idle);
    return e;
}

bool CheckShieldBruteBlock(const EnemyUnit& defender, Vector3 attackerPos, bool isHeavy, bool isSpell) {
    if (!defender.hasTowerShield || !defender.shieldRaised) return false;
    if (defender.state == EnemyState::Staggered || defender.state == EnemyState::Attack) return false;
    if (isHeavy || isSpell) return false; // Heavy attacks & spells crack the tower shield

    const Vector3 toAttacker = SafeNormalize({attackerPos.x - defender.pos.x, 0.0f, attackerPos.z - defender.pos.z},
                                             {0.0f, 0.0f, 1.0f});
    const Vector3 fwd{std::sin(defender.yaw), 0.0f, std::cos(defender.yaw)};
    return Vector3DotProduct(fwd, toAttacker) > 0.35f; // Frontal ~70 deg cone
}

bool CheckMalakorPhaseTransition(EnemyUnit& boss) {
    if (!boss.isBoss || boss.bossPhase >= 2) return false;
    if (boss.hp > 0.0f && boss.hp <= boss.maxHp * 0.50f) {
        boss.bossPhase = 2;
        boss.enraged = true;
        boss.enrageTimer = 999.0f;
        boss.posture = boss.maxPosture;
        boss.aoeCooldown = 1.6f;
        return true;
    }
    return false;
}

void UpdateEnemy(EnemyUnit& e,
                 std::vector<EnemyUnit>& allEnemies,
                 int targetSlot,
                 Vector3 targetPos,
                 bool hasTarget,
                 const std::function<float(float, float)>& heightFn,
                 const EnemyAiCallbacks& cb,
                 float globalTime,
                 float dt) {
    (void)allEnemies;
    if (e.state == EnemyState::Dead) return;

    const EnemyArchetypeSpec& spec = GetEnemyArchetype(e.tier);

    e.attackCooldown = std::max(0.0f, e.attackCooldown - dt);
    e.aoeCooldown    = std::max(0.0f, e.aoeCooldown - dt);
    e.enrageCooldown = std::max(0.0f, e.enrageCooldown - dt);
    e.slowTimer      = std::max(0.0f, e.slowTimer - dt);
    if (e.enrageTimer > 0.0f && e.bossPhase < 2) {
        e.enrageTimer = std::max(0.0f, e.enrageTimer - dt);
        if (e.enrageTimer <= 0.0f) e.enraged = false;
    }
    if (e.tauntTimer > 0.0f) {
        e.tauntTimer = std::max(0.0f, e.tauntTimer - dt);
        if (e.tauntTimer <= 0.0f) e.tauntedBySlot = -1;
    }

    const float rageMult = e.enraged ? 1.28f : 1.0f;
    const float slowMult = (e.slowTimer > 0.0f) ? 0.52f : 1.0f;
    const float moveSpd  = spec.moveSpeed * slowMult * rageMult;

    if (e.state != EnemyState::Staggered && e.posture < e.maxPosture) {
        e.posture = std::min(e.maxPosture, e.posture + 7.0f * dt);
    }

    if (!hasTarget) {
        e.state = EnemyState::Idle;
        e.telegraph = TelegraphKind::None;
        e.rig.UpdateTimers(dt, 0.0f, e.yaw, ChibiAnimState::Idle);
        e.rig.EvaluatePose(e.pos, globalTime);
        return;
    }

    const Vector3 toTarget{targetPos.x - e.pos.x, 0.0f, targetPos.z - e.pos.z};
    const float dist = std::sqrt(toTarget.x * toTarget.x + toTarget.z * toTarget.z);
    const Vector3 dir = SafeNormalize(toTarget, {0.0f, 0.0f, 1.0f});
    const float targetYaw = std::atan2(dir.x, dir.z);

    // Shield-Brute keeps shield raised during neutral chase/idle
    e.shieldRaised = (e.hasTowerShield &&
                      (e.state == EnemyState::Idle || e.state == EnemyState::Chase || e.state == EnemyState::Recover));

    float speedNorm = 0.0f;
    ChibiAnimState desired = ChibiAnimState::Idle;

    switch (e.state) {
        case EnemyState::Idle:
            if (dist < (e.isBoss ? 48.0f : 36.0f)) {
                e.state = EnemyState::Chase;
            }
            break;

        case EnemyState::Chase: {
            e.yaw = LerpAngle(e.yaw, targetYaw, ClampF(8.5f * dt, 0.0f, 1.0f));
            if (e.tier == AshfangTier::CinderbowMarksman) {
                if (dist > spec.attackRange) {
                    e.pos.x += dir.x * moveSpd * dt;
                    e.pos.z += dir.z * moveSpd * dt;
                    speedNorm = 0.72f;
                    desired = ChibiAnimState::Run;
                } else if (dist < 7.5f) {
                    e.pos.x -= dir.x * moveSpd * 0.6f * dt;
                    e.pos.z -= dir.z * moveSpd * 0.6f * dt;
                    speedNorm = 0.45f;
                    desired = ChibiAnimState::Run;
                }
                if (e.attackCooldown <= 0.0f && dist <= spec.attackRange + 2.0f) {
                    e.state = EnemyState::Windup;
                    e.stateTimer = 0.0f;
                    e.windupDuration = 0.66f;
                    e.hitDelivered = false;
                    e.telegraph = TelegraphKind::AmberParriable;
                }
            } else if (e.tier == AshfangTier::HexPyreCultist) {
                if (dist > spec.attackRange * 0.85f) {
                    e.pos.x += dir.x * moveSpd * dt;
                    e.pos.z += dir.z * moveSpd * dt;
                    speedNorm = 0.62f;
                    desired = ChibiAnimState::Run;
                }
                // Cast Ally Enrage periodically
                if (e.enrageCooldown <= 0.0f && dist < 24.0f) {
                    e.enrageCooldown = 9.5f;
                    if (cb.onEnrageAllies) cb.onEnrageAllies(e.pos, 18.0f);
                    if (cb.onPopup) cb.onPopup(MulAdd(e.pos, {0, 1, 0}, 2.9f), "HEX ENRAGE!", {255, 92, 186, 255}, false);
                    e.rig.SetAnimState(ChibiAnimState::SpellCast);
                } else if (e.aoeCooldown <= 0.0f && dist <= 22.0f) {
                    e.aoeCooldown = 4.4f;
                    e.attackCooldown = 1.6f;
                    e.state = EnemyState::Windup;
                    e.stateTimer = 0.0f;
                    e.windupDuration = 0.72f;
                    e.hitDelivered = false;
                    e.telegraph = TelegraphKind::CrimsonUnblockable;
                }
            } else if (e.tier == AshfangTier::DreadBoarOutrider) {
                if (dist > 6.5f && dist < 22.0f && e.attackCooldown <= 0.0f) {
                    // Initiate crimson-telegraphed boar charge!
                    e.state = EnemyState::Windup;
                    e.stateTimer = 0.0f;
                    e.windupDuration = 0.78f;
                    e.chargeDir = dir;
                    e.hitDelivered = false;
                    e.telegraph = TelegraphKind::CrimsonUnblockable;
                } else if (dist > spec.attackRange) {
                    e.pos.x += dir.x * moveSpd * dt;
                    e.pos.z += dir.z * moveSpd * dt;
                    speedNorm = 0.90f;
                    desired = ChibiAnimState::Run;
                } else if (e.attackCooldown <= 0.0f) {
                    e.state = EnemyState::Windup;
                    e.stateTimer = 0.0f;
                    e.windupDuration = 0.62f;
                    e.hitDelivered = false;
                    e.telegraph = TelegraphKind::AmberParriable;
                }
            } else {
                // Raider Scout, Ironhide Shield-Brute, Warlord Malakor
                if (dist > spec.attackRange) {
                    e.pos.x += dir.x * moveSpd * dt;
                    e.pos.z += dir.z * moveSpd * dt;
                    speedNorm = 0.85f;
                    desired = ChibiAnimState::Run;
                }
                if (e.isBoss && e.bossPhase == 2 && e.aoeCooldown <= 0.0f && dist < 26.0f) {
                    e.aoeCooldown = 5.2f;
                    if (cb.onQueueAoePillar) {
                        for (int k = 0; k < 4; ++k) {
                            const float ang = static_cast<float>(k) * (kPi * 0.5f) + e.yaw;
                            Vector3 p{e.pos.x + std::cos(ang) * 7.5f, e.pos.y, e.pos.z + std::sin(ang) * 7.5f};
                            cb.onQueueAoePillar(p, 4.2f, 1.05f, 34.0f, {255, 86, 28, 255});
                        }
                        cb.onQueueAoePillar(targetPos, 4.0f, 1.15f, 36.0f, {255, 58, 24, 255});
                    }
                    if (cb.onPopup) cb.onPopup(MulAdd(e.pos, {0, 1, 0}, 4.5f), "EMBER FISSURES!", {255, 118, 36, 255}, true);
                }
                if (dist <= spec.attackRange + 0.6f && e.attackCooldown <= 0.0f) {
                    ++e.swingCounter;
                    const bool unblockable = (e.swingCounter % 3 == 0);
                    e.state = EnemyState::Windup;
                    e.stateTimer = 0.0f;
                    e.windupDuration = (e.isBoss && e.bossPhase == 2) ? 0.54f : (unblockable ? 0.86f : 0.64f);
                    e.hitDelivered = false;
                    e.telegraph = unblockable ? TelegraphKind::CrimsonUnblockable : TelegraphKind::AmberParriable;
                }
            }
            break;
        }

        case EnemyState::Windup:
            e.stateTimer += dt;
            e.yaw = LerpAngle(e.yaw, targetYaw, ClampF(6.0f * dt, 0.0f, 1.0f));
            desired = (e.tier == AshfangTier::HexPyreCultist) ? ChibiAnimState::SpellCast : ChibiAnimState::ComboHeavy;
            if (e.stateTimer >= e.windupDuration) {
                e.stateTimer = 0.0f;
                if (e.tier == AshfangTier::DreadBoarOutrider && e.telegraph == TelegraphKind::CrimsonUnblockable) {
                    e.state = EnemyState::Charging;
                    e.chargeTimer = 0.72f;
                } else {
                    e.state = EnemyState::Attack;
                }
            }
            break;

        case EnemyState::Charging: {
            e.stateTimer += dt;
            e.chargeTimer -= dt;
            e.pos.x += e.chargeDir.x * 16.5f * slowMult * dt;
            e.pos.z += e.chargeDir.z * 16.5f * slowMult * dt;
            speedNorm = 1.0f;
            desired = ChibiAnimState::Run;
            if (!e.hitDelivered && dist < 3.2f) {
                e.hitDelivered = true;
                if (cb.onMeleeHitHero) cb.onMeleeHitHero(e, targetSlot, spec.damage * 1.25f * rageMult, true);
            }
            if (e.chargeTimer <= 0.0f) {
                e.state = EnemyState::Recover;
                e.stateTimer = 0.0f;
                e.telegraph = TelegraphKind::None;
                e.attackCooldown = 1.85f;
            }
            break;
        }

        case EnemyState::Attack:
            e.stateTimer += dt;
            desired = (e.tier == AshfangTier::HexPyreCultist) ? ChibiAnimState::SpellCast : ChibiAnimState::ComboLight1;
            if (!e.hitDelivered && e.stateTimer >= 0.06f) {
                e.hitDelivered = true;
                if (e.tier == AshfangTier::CinderbowMarksman) {
                    if (cb.onFireBolt) {
                        const Vector3 orig{e.pos.x, e.pos.y + 1.45f, e.pos.z};
                        cb.onFireBolt(e, orig, dir, 22.0f, spec.damage * rageMult, false);
                    }
                } else if (e.tier == AshfangTier::HexPyreCultist) {
                    if (cb.onQueueAoePillar) {
                        cb.onQueueAoePillar(targetPos, 3.8f, 1.1f, spec.damage * rageMult, {255, 68, 178, 255});
                    }
                } else if (dist <= spec.attackRange + 1.5f) {
                    const bool unblockable = (e.telegraph == TelegraphKind::CrimsonUnblockable);
                    if (cb.onMeleeHitHero) cb.onMeleeHitHero(e, targetSlot, spec.damage * rageMult, unblockable);
                }
            }
            if (e.stateTimer >= 0.28f) {
                e.state = EnemyState::Recover;
                e.stateTimer = 0.0f;
                e.telegraph = TelegraphKind::None;
                e.attackCooldown = (e.isBoss && e.bossPhase == 2) ? 0.65f : (e.isRanged ? 1.55f : 1.05f);
            }
            break;

        case EnemyState::Recover:
            e.stateTimer += dt;
            if (e.stateTimer >= 0.36f) {
                e.state = EnemyState::Chase;
            }
            break;

        case EnemyState::Staggered:
            e.stateTimer += dt;
            e.telegraph = TelegraphKind::None;
            desired = ChibiAnimState::GuardBreak;
            if (e.stateTimer >= 2.2f) {
                e.state = EnemyState::Chase;
                e.posture = e.maxPosture;
                e.attackCooldown = 0.9f;
            }
            break;

        case EnemyState::Dead:
            break;
    }

    if (heightFn) {
        e.pos.y = heightFn(e.pos.x, e.pos.z);
    }
    e.rig.UpdateTimers(dt, speedNorm, e.yaw, desired);
    e.rig.EvaluatePose(e.pos, globalTime);
}

} // namespace EnemyAI

} // namespace ec
