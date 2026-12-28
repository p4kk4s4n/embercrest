use embercrest_combat::combat::{
    check_malakor_phase_transition, get_enemy_archetype, CombatEnemy, EnemyState, TelegraphKind,
};
use embercrest_core::math::{dist_2d, safe_normalize, ColorRgba};
use embercrest_core::types::AshfangTier;
use glam::Vec3;

#[derive(Clone, Debug, PartialEq)]
pub enum EnemyAiEvent {
    MeleeHitHero {
        slot: usize,
        damage: f32,
        unblockable: bool,
    },
    FireBolt {
        origin: Vec3,
        dir: Vec3,
        speed: f32,
        damage: f32,
        unblockable: bool,
    },
    QueueAoePillar {
        target_pos: Vec3,
        radius: f32,
        delay_sec: f32,
        damage: f32,
        color: ColorRgba,
    },
    EnrageAllies {
        center: Vec3,
        radius: f32,
    },
    Popup {
        pos: Vec3,
        text: String,
        color: ColorRgba,
        big: bool,
    },
    Burst {
        pos: Vec3,
        color: ColorRgba,
        count: usize,
    },
}

#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct EnemyAiStepInput {
    pub target_slot: usize,
    pub target_pos: Vec3,
    pub has_target: bool,
    pub global_time: f32,
    pub dt: f32,
}

/// Steps a single Ashfang enemy AI unit (all 6 tiers + 2-phase Warlord Malakor).
pub fn step_enemy_ai<F: Fn(f32, f32) -> f32>(
    e: &mut CombatEnemy,
    input: &EnemyAiStepInput,
    height_fn: F,
) -> Vec<EnemyAiEvent> {
    let mut events = Vec::new();
    if e.state == EnemyState::Dead {
        return events;
    }

    let dt = input.dt;
    let spec = get_enemy_archetype(e.tier);
    e.attack_cooldown = (e.attack_cooldown - dt).max(0.0);
    e.aoe_cooldown = (e.aoe_cooldown - dt).max(0.0);
    e.enrage_cooldown = (e.enrage_cooldown - dt).max(0.0);
    e.slow_timer = (e.slow_timer - dt).max(0.0);
    e.flash_timer = (e.flash_timer - dt).max(0.0);
    if e.enrage_timer > 0.0 && e.boss_phase < 2 {
        e.enrage_timer = (e.enrage_timer - dt).max(0.0);
        if e.enrage_timer <= 0.0 {
            e.enraged = false;
        }
    }

    if check_malakor_phase_transition(e) {
        events.push(EnemyAiEvent::Popup {
            pos: e.pos + Vec3::Y * 4.2,
            text: "PHASE 2: EMBER FURY!".to_string(),
            color: ColorRgba::new(255, 108, 32, 255),
            big: true,
        });
        events.push(EnemyAiEvent::Burst {
            pos: e.pos + Vec3::Y * 2.0,
            color: ColorRgba::new(255, 118, 28, 255),
            count: 28,
        });
    }

    let speed_mult =
        (if e.enraged { 1.28 } else { 1.0 }) * (if e.slow_timer > 0.0 { 0.55 } else { 1.0 });
    let dist = dist_2d(e.pos.x, e.pos.z, input.target_pos.x, input.target_pos.z);
    let to_target = safe_normalize(
        Vec3::new(
            input.target_pos.x - e.pos.x,
            0.0,
            input.target_pos.z - e.pos.z,
        ),
        Vec3::Z,
    );

    match e.state {
        EnemyState::Staggered => {
            e.state_timer += dt;
            if e.state_timer >= 2.8 {
                e.posture = e.max_posture;
                e.state = EnemyState::Recover;
                e.state_timer = 0.0;
            }
        }
        EnemyState::Idle => {
            if input.has_target && dist <= if e.is_boss { 52.0 } else { 32.0 } {
                e.state = EnemyState::Chase;
            }
        }
        EnemyState::Chase => {
            if !input.has_target || dist > if e.is_boss { 68.0 } else { 46.0 } {
                e.state = EnemyState::Idle;
                return events;
            }
            e.yaw = to_target.x.atan2(to_target.z);

            // Dread-Boar Outrider charge initiation.
            if e.tier == AshfangTier::DreadBoarOutrider
                && (8.0..=18.0).contains(&dist)
                && e.attack_cooldown <= 0.0
            {
                e.charge_dir = to_target;
                e.charge_timer = 1.05;
                e.state = EnemyState::Charging;
                e.telegraph = TelegraphKind::CrimsonUnblockable;
                e.hit_delivered = false;
                return events;
            }

            // Hex-Pyre Cultist delayed flame pillar + ally enrage.
            if e.tier == AshfangTier::HexPyreCultist && e.aoe_cooldown <= 0.0 && dist <= 18.0 {
                e.aoe_cooldown = 4.2;
                events.push(EnemyAiEvent::QueueAoePillar {
                    target_pos: input.target_pos,
                    radius: 3.6,
                    delay_sec: 1.1,
                    damage: spec.damage,
                    color: ColorRgba::new(255, 72, 168, 255),
                });
                if e.enrage_cooldown <= 0.0 {
                    e.enrage_cooldown = 8.5;
                    events.push(EnemyAiEvent::EnrageAllies {
                        center: e.pos,
                        radius: 14.0,
                    });
                }
            }

            if dist <= spec.attack_range && e.attack_cooldown <= 0.0 {
                e.state = EnemyState::Windup;
                e.state_timer = 0.0;
                e.hit_delivered = false;
                e.swing_counter += 1;
                let unblockable = e.swing_counter % 3 == 0
                    || (e.is_boss && e.boss_phase >= 2 && e.swing_counter % 2 == 0);
                e.telegraph = if unblockable {
                    TelegraphKind::CrimsonUnblockable
                } else {
                    TelegraphKind::AmberParriable
                };
                e.windup_duration = if e.is_boss { 0.82 } else { 0.68 };
            } else if dist > spec.attack_range * 0.82 {
                e.pos += to_target * (spec.move_speed * speed_mult * dt);
                e.pos.y = height_fn(e.pos.x, e.pos.z);
            }
        }
        EnemyState::Charging => {
            e.charge_timer -= dt;
            e.pos += e.charge_dir * (spec.move_speed * 2.15 * dt);
            e.pos.y = height_fn(e.pos.x, e.pos.z);
            if !e.hit_delivered && dist <= 2.9 {
                e.hit_delivered = true;
                events.push(EnemyAiEvent::MeleeHitHero {
                    slot: input.target_slot,
                    damage: spec.damage * 1.25,
                    unblockable: true,
                });
            }
            if e.charge_timer <= 0.0 {
                e.telegraph = TelegraphKind::None;
                e.state = EnemyState::Recover;
                e.state_timer = 0.0;
                e.attack_cooldown = 2.1;
            }
        }
        EnemyState::Windup => {
            e.state_timer += dt;
            if e.state_timer >= e.windup_duration {
                e.state = EnemyState::Attack;
                e.state_timer = 0.0;
            }
        }
        EnemyState::Attack => {
            e.state_timer += dt;
            if !e.hit_delivered {
                e.hit_delivered = true;
                let unblockable = e.telegraph == TelegraphKind::CrimsonUnblockable;
                if e.is_ranged {
                    let origin = e.pos + Vec3::Y * 1.2;
                    events.push(EnemyAiEvent::FireBolt {
                        origin,
                        dir: to_target,
                        speed: 22.0,
                        damage: spec.damage,
                        unblockable,
                    });
                } else if dist <= spec.attack_range + 1.2 {
                    events.push(EnemyAiEvent::MeleeHitHero {
                        slot: input.target_slot,
                        damage: spec.damage * if unblockable { 1.3 } else { 1.0 },
                        unblockable,
                    });
                }
            }
            if e.state_timer >= 0.25 {
                e.telegraph = TelegraphKind::None;
                e.state = EnemyState::Recover;
                e.state_timer = 0.0;
                e.attack_cooldown = if e.is_boss && e.boss_phase >= 2 {
                    0.9
                } else {
                    1.45
                };
            }
        }
        EnemyState::Recover => {
            e.state_timer += dt;
            if e.state_timer >= 0.55 {
                e.state = EnemyState::Chase;
            }
        }
        EnemyState::Dead => {}
    }

    events
}
