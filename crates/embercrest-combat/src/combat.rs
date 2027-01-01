use std::f32::consts::TAU;

use embercrest_core::config::{
    DODGE_IFRAME_SEC, DODGE_ROLL_DURATION, GUARD_BREAK_DURATION, IMPACT_HITSTOP_SEC,
    PARRY_SLOWMO_DURATION, PARRY_SLOWMO_SCALE, RIPOSTE_WINDOW_SEC, TIMED_PARRY_WINDOW,
};
use embercrest_core::math::{dist_2d, safe_normalize, ColorRgba, Rng};
use embercrest_core::rig_contract::HeroClassId;
use embercrest_core::types::{AshfangTier, WeaponId, ASHFANG_TIER_COUNT};
use embercrest_world::camps::{CampZone, EnemyCamp};
use glam::Vec3;
use serde::{Deserialize, Serialize};

use crate::skill_tree::SkillTree;
use crate::weapons::{class_crit_chance, default_weapon_for_class, get_weapon_def};

const GOLD: ColorRgba = ColorRgba::new(255, 203, 0, 255);
const WHITE: ColorRgba = ColorRgba::new(255, 255, 255, 255);
const RED: ColorRgba = ColorRgba::new(230, 41, 55, 255);

#[repr(u8)]
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq, Hash, Serialize, Deserialize)]
pub enum TelegraphKind {
    #[default]
    None = 0,
    AmberParriable = 1,
    CrimsonUnblockable = 2,
}

#[repr(u8)]
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq, Hash, Serialize, Deserialize)]
pub enum EnemyState {
    #[default]
    Idle = 0,
    Chase = 1,
    Windup = 2,
    Attack = 3,
    Recover = 4,
    Staggered = 5,
    Charging = 6,
    Dead = 7,
}

#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub enum CombatAnimEvent {
    #[default]
    None,
    LightSlash(u8),
    HeavySlash,
    Riposte,
    Block,
    Parry,
    CastSkill(u8),
    Flinch,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct EnemyArchetypeSpec {
    pub tier: AshfangTier,
    pub name: &'static str,
    pub max_hp: f32,
    pub max_posture: f32,
    pub move_speed: f32,
    pub attack_range: f32,
    pub damage: f32,
    pub xp_reward: i32,
    pub level: i32,
    pub scale: f32,
    pub is_ranged: bool,
    pub has_tower_shield: bool,
    pub is_boss: bool,
}

const ARCHETYPES: [EnemyArchetypeSpec; ASHFANG_TIER_COUNT] = [
    EnemyArchetypeSpec {
        tier: AshfangTier::RaiderScout,
        name: "Ashfang Raider Scout",
        max_hp: 125.0,
        max_posture: 65.0,
        move_speed: 5.8,
        attack_range: 2.55,
        damage: 16.0,
        xp_reward: 45,
        level: 3,
        scale: 1.00,
        is_ranged: false,
        has_tower_shield: false,
        is_boss: false,
    },
    EnemyArchetypeSpec {
        tier: AshfangTier::CinderbowMarksman,
        name: "Cinderbow Marksman",
        max_hp: 110.0,
        max_posture: 58.0,
        move_speed: 4.4,
        attack_range: 17.5,
        damage: 18.0,
        xp_reward: 55,
        level: 5,
        scale: 1.00,
        is_ranged: true,
        has_tower_shield: false,
        is_boss: false,
    },
    EnemyArchetypeSpec {
        tier: AshfangTier::IronhideShieldBrute,
        name: "Ironhide Shield-Brute",
        max_hp: 255.0,
        max_posture: 120.0,
        move_speed: 4.0,
        attack_range: 3.1,
        damage: 24.0,
        xp_reward: 95,
        level: 8,
        scale: 1.16,
        is_ranged: false,
        has_tower_shield: true,
        is_boss: false,
    },
    EnemyArchetypeSpec {
        tier: AshfangTier::HexPyreCultist,
        name: "Hex-Pyre Cultist",
        max_hp: 165.0,
        max_posture: 72.0,
        move_speed: 4.2,
        attack_range: 15.0,
        damage: 28.0,
        xp_reward: 110,
        level: 10,
        scale: 1.04,
        is_ranged: true,
        has_tower_shield: false,
        is_boss: false,
    },
    EnemyArchetypeSpec {
        tier: AshfangTier::DreadBoarOutrider,
        name: "Dread-Boar Outrider",
        max_hp: 310.0,
        max_posture: 130.0,
        move_speed: 6.8,
        attack_range: 4.2,
        damage: 30.0,
        xp_reward: 150,
        level: 12,
        scale: 1.24,
        is_ranged: false,
        has_tower_shield: false,
        is_boss: false,
    },
    EnemyArchetypeSpec {
        tier: AshfangTier::WarlordMalakor,
        name: "Warlord Malakor",
        max_hp: 1150.0,
        max_posture: 220.0,
        move_speed: 5.1,
        attack_range: 4.8,
        damage: 38.0,
        xp_reward: 800,
        level: 18,
        scale: 1.65,
        is_ranged: false,
        has_tower_shield: false,
        is_boss: true,
    },
];

pub fn get_enemy_archetype(tier: AshfangTier) -> &'static EnemyArchetypeSpec {
    &ARCHETYPES[tier as usize]
}

#[derive(Clone, Debug, PartialEq)]
pub struct CombatEnemy {
    pub id: i32,
    pub camp_id: i32,
    pub tier: AshfangTier,
    pub is_ranged: bool,
    pub has_tower_shield: bool,
    pub is_boss: bool,
    pub name: String,
    pub home_pos: Vec3,
    pub pos: Vec3,
    pub yaw: f32,
    pub scale: f32,
    pub hp: f32,
    pub max_hp: f32,
    pub posture: f32,
    pub max_posture: f32,
    pub level: i32,
    pub state: EnemyState,
    pub telegraph: TelegraphKind,
    pub state_timer: f32,
    pub windup_duration: f32,
    pub attack_cooldown: f32,
    pub swing_counter: i32,
    pub hit_delivered: bool,
    pub taunted_by_slot: Option<usize>,
    pub taunt_timer: f32,
    pub slow_timer: f32,
    pub shield_raised: bool,
    pub enraged: bool,
    pub enrage_timer: f32,
    pub boss_phase: u8,
    pub charge_timer: f32,
    pub charge_dir: Vec3,
    pub aoe_cooldown: f32,
    pub enrage_cooldown: f32,
    pub flash_color: ColorRgba,
    pub flash_timer: f32,
}

impl CombatEnemy {
    pub fn create(id: i32, camp_id: i32, tier: AshfangTier, pos: Vec3, yaw: f32) -> Self {
        let spec = get_enemy_archetype(tier);
        Self {
            id,
            camp_id,
            tier,
            is_ranged: spec.is_ranged,
            has_tower_shield: spec.has_tower_shield,
            is_boss: spec.is_boss,
            name: spec.name.to_string(),
            home_pos: pos,
            pos,
            yaw,
            scale: spec.scale,
            hp: spec.max_hp,
            max_hp: spec.max_hp,
            posture: spec.max_posture,
            max_posture: spec.max_posture,
            level: spec.level,
            state: EnemyState::Idle,
            telegraph: TelegraphKind::None,
            state_timer: 0.0,
            windup_duration: 0.70,
            attack_cooldown: 0.65 + (id.rem_euclid(3)) as f32 * 0.25,
            swing_counter: 0,
            hit_delivered: false,
            taunted_by_slot: None,
            taunt_timer: 0.0,
            slow_timer: 0.0,
            shield_raised: spec.has_tower_shield,
            enraged: false,
            enrage_timer: 0.0,
            boss_phase: 1,
            charge_timer: 0.0,
            charge_dir: Vec3::Z,
            aoe_cooldown: 2.8,
            enrage_cooldown: 7.5,
            flash_color: WHITE,
            flash_timer: 0.0,
        }
    }

    pub fn trigger_flash(&mut self, color: ColorRgba, duration: f32) {
        self.flash_color = color;
        self.flash_timer = duration;
    }
}

/// Returns true if an Ironhide Shield-Brute blocks a light frontal attack.
pub fn check_shield_brute_block(
    defender: &CombatEnemy,
    attacker_pos: Vec3,
    is_heavy: bool,
    is_spell: bool,
) -> bool {
    if !defender.has_tower_shield || !defender.shield_raised {
        return false;
    }
    if matches!(defender.state, EnemyState::Staggered | EnemyState::Attack) {
        return false;
    }
    if is_heavy || is_spell {
        return false;
    }
    let to_attacker = safe_normalize(
        Vec3::new(
            attacker_pos.x - defender.pos.x,
            0.0,
            attacker_pos.z - defender.pos.z,
        ),
        Vec3::Z,
    );
    let fwd = Vec3::new(defender.yaw.sin(), 0.0, defender.yaw.cos());
    fwd.dot(to_attacker) > 0.35
}

/// Transitions Warlord Malakor from Phase 1 to Phase 2 Ember Fury at <= 50% HP.
pub fn check_malakor_phase_transition(boss: &mut CombatEnemy) -> bool {
    if !boss.is_boss || boss.boss_phase >= 2 {
        return false;
    }
    if boss.hp > 0.0 && boss.hp <= boss.max_hp * 0.50 {
        boss.boss_phase = 2;
        boss.enraged = true;
        boss.enrage_timer = 999.0;
        boss.posture = boss.max_posture;
        boss.aoe_cooldown = 1.6;
        true
    } else {
        false
    }
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct CombatHeroSlot {
    pub active: bool,
    pub class_id: HeroClassId,
    pub pos: Vec3,
    pub yaw: f32,
    pub hp: f32,
    pub max_hp: f32,
    pub stamina: f32,
    pub max_stamina: f32,
    pub mana: f32,
    pub max_mana: f32,
    pub level: i32,
    pub dodge_timer: f32,
    pub flinch_timer: f32,
}

impl Default for CombatHeroSlot {
    fn default() -> Self {
        Self {
            active: false,
            class_id: HeroClassId::VanguardKnight,
            pos: Vec3::ZERO,
            yaw: 0.0,
            hp: 180.0,
            max_hp: 180.0,
            stamina: 120.0,
            max_stamina: 120.0,
            mana: 80.0,
            max_mana: 80.0,
            level: 1,
            dodge_timer: 0.0,
            flinch_timer: 0.0,
        }
    }
}

#[derive(Clone, Debug, PartialEq)]
pub struct HeroCombatState {
    pub weapon_id: WeaponId,
    pub combo_step: u8,
    pub heavy_swing: bool,
    pub attack_timer: f32,
    pub attack_duration: f32,
    pub combo_window_timer: f32,
    pub attack_buffer: f32,
    pub hit_applied: bool,
    pub parry_window_timer: f32,
    pub blocking: bool,
    pub prev_block_held: bool,
    pub guard_break_timer: f32,
    pub riposte_ready_timer: f32,
    pub riposte_target_id: Option<i32>,
    pub counter_cast_bonus_timer: f32,
    pub tempo_buff_timer: f32,
    pub bulwark_buff_timer: f32,
    pub skill_cooldowns: [f32; 4],
    pub weapon_forge_dmg_mult: f32,
    pub weapon_forge_posture_mult: f32,
    pub xp: i32,
    pub xp_to_next: i32,
    pub skill_points: i32,
    pub skill_tree: SkillTree,
    pub last_anim_event: CombatAnimEvent,
}

impl Default for HeroCombatState {
    fn default() -> Self {
        Self {
            weapon_id: WeaponId::BroadswordAndShield,
            combo_step: 0,
            heavy_swing: false,
            attack_timer: 0.0,
            attack_duration: 0.34,
            combo_window_timer: 0.0,
            attack_buffer: 0.0,
            hit_applied: false,
            parry_window_timer: 0.0,
            blocking: false,
            prev_block_held: false,
            guard_break_timer: 0.0,
            riposte_ready_timer: 0.0,
            riposte_target_id: None,
            counter_cast_bonus_timer: 0.0,
            tempo_buff_timer: 0.0,
            bulwark_buff_timer: 0.0,
            skill_cooldowns: [0.0; 4],
            weapon_forge_dmg_mult: 1.0,
            weapon_forge_posture_mult: 1.0,
            xp: 0,
            xp_to_next: 100,
            skill_points: 2,
            skill_tree: SkillTree::new(),
            last_anim_event: CombatAnimEvent::None,
        }
    }
}

#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct CombatProjectile {
    pub pos: Vec3,
    pub vel: Vec3,
    pub radius: f32,
    pub damage: f32,
    pub posture_dmg: f32,
    pub life: f32,
    pub from_player: bool,
    pub owner_slot: usize,
    pub homing: bool,
    pub piercing: bool,
    pub unblockable: bool,
    pub color: ColorRgba,
}

#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct PendingAoeBlast {
    pub pos: Vec3,
    pub radius: f32,
    pub timer: f32,
    pub max_time: f32,
    pub damage: f32,
    pub color: ColorRgba,
}

#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct GroundRuneVfx {
    pub pos: Vec3,
    pub radius: f32,
    pub age: f32,
    pub max_age: f32,
    pub color: ColorRgba,
    pub kind: u8,
}

#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct SparkParticle {
    pub pos: Vec3,
    pub vel: Vec3,
    pub life: f32,
    pub max_life: f32,
    pub size: f32,
    pub color: ColorRgba,
}

#[derive(Clone, Debug, Default, PartialEq)]
pub struct FloatingPopup {
    pub world_pos: Vec3,
    pub text: String,
    pub age: f32,
    pub lifetime: f32,
    pub color: ColorRgba,
    pub big: bool,
}

#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct CombatInput {
    pub light_attack_pressed: bool,
    pub heavy_attack_pressed: bool,
    pub block_held: bool,
    pub parry_tap_pressed: bool,
    pub skill_pressed: [bool; 4],
}

#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct DamageSpec {
    pub dmg: f32,
    pub posture_dmg: f32,
    pub is_riposte: bool,
    pub is_heavy: bool,
    pub is_spell: bool,
}

#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct IncomingHit {
    pub attacker_idx: Option<usize>,
    pub damage: f32,
    pub unblockable: bool,
    pub is_projectile: bool,
}

#[derive(Clone, Debug)]
pub struct CombatSystem {
    hero_states: [HeroCombatState; 4],
    raiders: Vec<CombatEnemy>,
    next_enemy_id: i32,
    raiders_enabled: bool,
    hitstop_timer: f32,
    slow_mo_timer: f32,
    rng: Rng,
    projectiles: Vec<CombatProjectile>,
    pending_aoes: Vec<PendingAoeBlast>,
    runes: Vec<GroundRuneVfx>,
    particles: Vec<SparkParticle>,
    popups: Vec<FloatingPopup>,
}

impl Default for CombatSystem {
    fn default() -> Self {
        Self::new()
    }
}

impl CombatSystem {
    pub fn new() -> Self {
        Self {
            hero_states: std::array::from_fn(|_| HeroCombatState::default()),
            raiders: Vec::new(),
            next_enemy_id: 1000,
            raiders_enabled: false,
            hitstop_timer: 0.0,
            slow_mo_timer: 0.0,
            rng: Rng::new(0x00C0_3BA7_2026),
            projectiles: Vec::new(),
            pending_aoes: Vec::new(),
            runes: Vec::new(),
            particles: Vec::new(),
            popups: Vec::new(),
        }
    }

    pub fn init_for_party(&mut self, heroes: &[CombatHeroSlot; 4]) {
        for (i, hero) in heroes.iter().enumerate() {
            self.hero_states[i] = HeroCombatState {
                weapon_id: default_weapon_for_class(hero.class_id),
                ..HeroCombatState::default()
            };
        }
        self.projectiles.clear();
        self.pending_aoes.clear();
        self.runes.clear();
        self.particles.clear();
        self.popups.clear();
        self.hitstop_timer = 0.0;
        self.slow_mo_timer = 0.0;
    }

    pub fn sync_class_weapon(&mut self, slot_idx: usize, cls: HeroClassId) {
        if let Some(hs) = self.hero_states.get_mut(slot_idx) {
            hs.weapon_id = default_weapon_for_class(cls);
        }
    }

    pub fn equip_weapon(&mut self, slot_idx: usize, weapon_id: WeaponId) {
        if let Some(hs) = self.hero_states.get_mut(slot_idx) {
            hs.weapon_id = weapon_id;
        }
    }

    pub fn populate_from_camps(&mut self, camps: &[EnemyCamp]) {
        self.raiders.clear();
        self.pending_aoes.clear();
        self.next_enemy_id = 1;
        for camp in camps {
            for sp in &camp.spawns {
                let id = self.next_enemy_id;
                self.next_enemy_id += 1;
                self.raiders
                    .push(CombatEnemy::create(id, camp.id, sp.tier, sp.pos, sp.yaw));
            }
        }
    }

    pub fn update_camp_clears(
        &mut self,
        camps: &mut [EnemyCamp],
        heroes: &mut [CombatHeroSlot; 4],
    ) -> Option<String> {
        for camp in camps {
            if camp.cleared || camp.spawns.is_empty() {
                continue;
            }
            let any_alive = self
                .raiders
                .iter()
                .any(|e| e.camp_id == camp.id && e.state != EnemyState::Dead);
            if !any_alive {
                camp.cleared = true;
                camp.loot_claimed = true;
                let bonus_xp = match camp.zone {
                    CampZone::AshfangStronghold => 600,
                    CampZone::PerimeterWarCamp => 240,
                    CampZone::MidPalisade => 140,
                    CampZone::OuterScout => 80,
                };
                for i in 0..4 {
                    if heroes[i].active {
                        self.grant_xp(heroes, i, bonus_xp);
                    }
                }
                if camp.zone != CampZone::OuterScout {
                    self.hero_states[0].skill_points += 1;
                }
                return Some(format!("{} CLEARED!", camp.name));
            }
        }
        None
    }

    pub fn spawn_training_raiders(&mut self, anchor: Vec3, height_fn: impl Fn(f32, f32) -> f32) {
        self.raiders.retain(|e| e.camp_id != -1);
        self.raiders_enabled = true;
        let squad = [
            (AshfangTier::RaiderScout, -3.2, 0.0),
            (AshfangTier::IronhideShieldBrute, 3.2, -1.2),
            (AshfangTier::CinderbowMarksman, 0.0, -6.5),
            (AshfangTier::HexPyreCultist, 4.8, -6.8),
        ];
        for (tier, ox, oz) in squad {
            let x = anchor.x + ox;
            let z = anchor.z + oz;
            let y = height_fn(x, z);
            let id = self.next_enemy_id;
            self.next_enemy_id += 1;
            self.raiders
                .push(CombatEnemy::create(id, -1, tier, Vec3::new(x, y, z), 0.0));
        }
    }

    pub fn clear_raiders(&mut self) {
        self.raiders.retain(|e| e.camp_id != -1);
        self.projectiles.clear();
        self.pending_aoes.clear();
        self.raiders_enabled = false;
    }

    pub fn raiders_active(&self) -> bool {
        self.raiders_enabled
    }

    pub fn spawn_drakefire_bolt(&mut self, origin: Vec3, dir: Vec3, dmg: f32) {
        self.projectiles.push(CombatProjectile {
            pos: origin,
            vel: dir * 34.0,
            radius: 1.05,
            damage: dmg,
            posture_dmg: 45.0,
            life: 1.9,
            from_player: true,
            owner_slot: 0,
            homing: false,
            piercing: true,
            unblockable: false,
            color: ColorRgba::new(255, 134, 32, 255),
        });
    }

    pub fn spawn_burst(&mut self, pos: Vec3, color: ColorRgba, count: usize, speed: f32) {
        for _ in 0..count {
            let a = self.rng.range(0.0, TAU);
            let up = self.rng.range(0.25, 1.0);
            let spd = speed * self.rng.range(0.45, 1.15);
            let max_life = self.rng.range(0.24, 0.52);
            self.particles.push(SparkParticle {
                pos,
                vel: Vec3::new(a.cos() * spd, up * spd * 0.85, a.sin() * spd),
                life: max_life,
                max_life,
                size: 0.14 * self.rng.range(0.7, 1.3),
                color,
            });
        }
    }

    pub fn push_popup(&mut self, pos: Vec3, text: String, color: ColorRgba, big: bool) {
        self.popups.push(FloatingPopup {
            world_pos: pos,
            text,
            age: 0.0,
            lifetime: if big { 1.3 } else { 0.9 },
            color,
            big,
        });
    }

    pub fn find_riposte_target_idx(&self, hero: &CombatHeroSlot) -> Option<usize> {
        let mut best_d = 5.0;
        let mut best_idx = None;
        for (i, r) in self.raiders.iter().enumerate() {
            if r.state != EnemyState::Staggered {
                continue;
            }
            let d = dist_2d(hero.pos.x, hero.pos.z, r.pos.x, r.pos.z);
            if d < best_d {
                best_d = d;
                best_idx = Some(i);
            }
        }
        best_idx
    }

    pub fn get_active_boss(&self, player_pos: Vec3, max_dist: f32) -> Option<&CombatEnemy> {
        self.raiders.iter().find(|e| {
            e.is_boss
                && e.state != EnemyState::Dead
                && dist_2d(player_pos.x, player_pos.z, e.pos.x, e.pos.z) <= max_dist
        })
    }

    fn grant_xp(&mut self, heroes: &mut [CombatHeroSlot; 4], slot_idx: usize, xp: i32) {
        let hs = &mut self.hero_states[slot_idx];
        let hero = &mut heroes[slot_idx];
        hs.xp += xp;
        let mut leveled = false;
        while hs.xp >= hs.xp_to_next {
            hs.xp -= hs.xp_to_next;
            hero.level += 1;
            hs.skill_points += 1;
            hs.xp_to_next = 100 + (hero.level - 1) * 55;
            hero.max_hp += 18.0;
            hero.hp = hero.max_hp;
            hero.mana = hero.max_mana;
            leveled = true;
        }
        if leveled {
            let p = hero.pos;
            self.push_popup(p + Vec3::Y * 2.4, "LEVEL UP! +1 SP".to_string(), GOLD, true);
            self.spawn_burst(p + Vec3::Y * 1.2, GOLD, 22, 9.0);
        }
    }

    pub fn current_time_scale(&self) -> f32 {
        if self.hitstop_timer > 0.0 {
            0.0
        } else if self.slow_mo_timer > 0.0 {
            PARRY_SLOWMO_SCALE
        } else {
            1.0
        }
    }

    /// Headless hero input step for a single slot; advances parry/block/attack/VFX timers.
    pub fn step_hero_inputs(
        &mut self,
        heroes: &mut [CombatHeroSlot; 4],
        slot_idx: usize,
        input: &CombatInput,
        dt: f32,
    ) -> f32 {
        self.hitstop_timer = (self.hitstop_timer - dt).max(0.0);
        self.slow_mo_timer = (self.slow_mo_timer - dt).max(0.0);

        if slot_idx < 4 {
            let hs = &mut self.hero_states[slot_idx];
            let bonuses = hs.skill_tree.compute_bonuses();
            hs.last_anim_event = CombatAnimEvent::None;
            hs.attack_timer = (hs.attack_timer - dt).max(0.0);
            hs.combo_window_timer = (hs.combo_window_timer - dt).max(0.0);
            hs.attack_buffer = (hs.attack_buffer - dt).max(0.0);
            hs.parry_window_timer = (hs.parry_window_timer - dt).max(0.0);
            hs.guard_break_timer = (hs.guard_break_timer - dt).max(0.0);
            hs.riposte_ready_timer = (hs.riposte_ready_timer - dt).max(0.0);
            hs.counter_cast_bonus_timer = (hs.counter_cast_bonus_timer - dt).max(0.0);
            hs.tempo_buff_timer = (hs.tempo_buff_timer - dt).max(0.0);
            hs.bulwark_buff_timer = (hs.bulwark_buff_timer - dt).max(0.0);
            for cd in &mut hs.skill_cooldowns {
                *cd = (*cd - dt).max(0.0);
            }

            if (input.parry_tap_pressed || (input.block_held && !hs.prev_block_held))
                && hs.guard_break_timer <= 0.0
            {
                hs.parry_window_timer = TIMED_PARRY_WINDOW + bonuses.parry_window_bonus;
            }
            hs.blocking = input.block_held && hs.guard_break_timer <= 0.0;
            hs.prev_block_held = input.block_held;

            if input.light_attack_pressed || input.heavy_attack_pressed {
                self.trigger_attack(heroes, slot_idx, input.heavy_attack_pressed);
            } else if hs.blocking && self.hero_states[slot_idx].attack_timer <= 0.0 {
                self.hero_states[slot_idx].last_anim_event = CombatAnimEvent::Block;
            }
        }

        self.update_vfx(dt);
        self.current_time_scale()
    }

    fn trigger_attack(&mut self, heroes: &mut [CombatHeroSlot; 4], slot_idx: usize, heavy: bool) {
        let hero = heroes[slot_idx];
        let hs = &self.hero_states[slot_idx];
        if hs.attack_timer > 0.0 || hs.guard_break_timer > 0.0 || hero.dodge_timer > 0.0 {
            return;
        }
        if let Some(rip_idx) = self.find_riposte_target_idx(&hero) {
            if hs.riposte_ready_timer > 0.0 || !heavy {
                let target = self.raiders[rip_idx].pos;
                heroes[slot_idx].yaw = (target.x - hero.pos.x).atan2(target.z - hero.pos.z);
                let w = get_weapon_def(hs.weapon_id);
                let spec = DamageSpec {
                    dmg: w.base_damage,
                    posture_dmg: 0.0,
                    is_riposte: true,
                    is_heavy: true,
                    is_spell: false,
                };
                self.apply_damage_to_enemy(heroes, slot_idx, rip_idx, spec);
                let hs_mut = &mut self.hero_states[slot_idx];
                hs_mut.attack_timer = 0.36;
                hs_mut.attack_duration = 0.36;
                hs_mut.hit_applied = true;
                hs_mut.last_anim_event = CombatAnimEvent::Riposte;
                return;
            }
        }

        let hs_mut = &mut self.hero_states[slot_idx];
        let w = get_weapon_def(hs_mut.weapon_id);
        if heavy {
            hs_mut.combo_step = 3;
            hs_mut.heavy_swing = true;
            hs_mut.last_anim_event = CombatAnimEvent::HeavySlash;
        } else {
            hs_mut.combo_step = if hs_mut.combo_window_timer > 0.0 {
                (hs_mut.combo_step + 1) % 3
            } else {
                0
            };
            hs_mut.heavy_swing = false;
            hs_mut.last_anim_event = CombatAnimEvent::LightSlash(hs_mut.combo_step);
        }
        let dur = w.combo_durations[hs_mut.combo_step as usize] / w.swing_speed;
        hs_mut.attack_timer = dur;
        hs_mut.attack_duration = dur;
        hs_mut.hit_applied = false;
    }

    pub fn apply_damage_to_enemy(
        &mut self,
        heroes: &mut [CombatHeroSlot; 4],
        attacker_slot: usize,
        enemy_idx: usize,
        spec: DamageSpec,
    ) -> Option<AshfangTier> {
        if enemy_idx >= self.raiders.len() || self.raiders[enemy_idx].state == EnemyState::Dead {
            return None;
        }
        let attacker = heroes[attacker_slot];
        let sb = self.hero_states[attacker_slot].skill_tree.compute_bonuses();
        let w = get_weapon_def(self.hero_states[attacker_slot].weapon_id);

        if !spec.is_riposte
            && check_shield_brute_block(
                &self.raiders[enemy_idx],
                attacker.pos,
                spec.is_heavy,
                spec.is_spell,
            )
        {
            let chip = spec.dmg * 0.15;
            let pos = self.raiders[enemy_idx].pos;
            self.raiders[enemy_idx].hp -= chip;
            self.raiders[enemy_idx].posture -= spec.posture_dmg * 0.25;
            self.push_popup(
                pos + Vec3::Y * 2.3,
                "SHIELD BLOCK!".to_string(),
                ColorRgba::new(192, 206, 224, 255),
                false,
            );
            self.spawn_burst(
                pos + Vec3::Y * 1.3,
                ColorRgba::new(224, 232, 245, 255),
                12,
                8.0,
            );
            self.hitstop_timer = self.hitstop_timer.max(IMPACT_HITSTOP_SEC * 0.6);
            return None;
        }

        let hs = &mut self.hero_states[attacker_slot];
        let mut mult = sb.melee_damage_mult * hs.weapon_forge_dmg_mult;
        if hs.tempo_buff_timer > 0.0 {
            mult *= 1.22;
        }
        if hs.counter_cast_bonus_timer > 0.0 {
            mult *= 1.0 + sb.counter_cast_bonus;
            hs.counter_cast_bonus_timer = 0.0;
        }
        let crit_chance = class_crit_chance(attacker.class_id) + w.crit_bonus;
        let is_crit = spec.is_riposte || self.rng.chance(crit_chance);
        if spec.is_riposte {
            mult *= 2.4 + sb.riposte_damage_mult;
        } else if is_crit {
            mult *= 1.5;
        }

        let final_dmg = spec.dmg * mult;
        let posture_dmg = spec.posture_dmg * sb.posture_damage_mult * hs.weapon_forge_posture_mult;
        let r = &mut self.raiders[enemy_idx];
        r.hp -= final_dmg;
        r.posture -= posture_dmg;
        r.trigger_flash(
            if spec.is_riposte { GOLD } else { WHITE },
            if spec.is_riposte { 0.22 } else { 0.12 },
        );
        let r_pos = r.pos;
        let phase2 = check_malakor_phase_transition(r);

        let popup_col = if spec.is_riposte {
            GOLD
        } else if is_crit {
            ColorRgba::new(255, 178, 68, 255)
        } else {
            WHITE
        };
        let label = if spec.is_riposte {
            format!("RIPOSTE! {}", final_dmg as i32)
        } else if is_crit {
            format!("{}!", final_dmg as i32)
        } else {
            format!("{}", final_dmg as i32)
        };
        self.push_popup(
            r_pos + Vec3::Y * 2.2,
            label,
            popup_col,
            spec.is_riposte || is_crit,
        );
        self.spawn_burst(
            r_pos + Vec3::Y * 1.2,
            if spec.is_riposte { GOLD } else { w.trail_core },
            if spec.is_riposte { 24 } else { 10 },
            if spec.is_riposte { 10.5 } else { 6.5 },
        );
        self.hitstop_timer = self.hitstop_timer.max(IMPACT_HITSTOP_SEC);

        if phase2 {
            self.runes.push(GroundRuneVfx {
                pos: r_pos + Vec3::Y * 0.18,
                radius: 11.0,
                age: 0.0,
                max_age: 1.25,
                color: ColorRgba::new(255, 92, 24, 240),
                kind: 0,
            });
            self.spawn_burst(
                r_pos + Vec3::Y * 2.0,
                ColorRgba::new(255, 118, 28, 255),
                34,
                14.0,
            );
            self.push_popup(
                r_pos + Vec3::Y * 4.4,
                "PHASE 2: EMBER FURY!".to_string(),
                ColorRgba::new(255, 108, 32, 255),
                true,
            );
        }

        let mut killed_tier = None;
        let r_mut = &mut self.raiders[enemy_idx];
        if spec.is_riposte {
            r_mut.posture = r_mut.max_posture;
            r_mut.state = EnemyState::Recover;
            r_mut.state_timer = 0.55;
            self.hero_states[attacker_slot].riposte_ready_timer = 0.0;
            self.hero_states[attacker_slot].riposte_target_id = None;
        } else if r_mut.hp > 0.0 && r_mut.posture <= 0.0 && r_mut.state != EnemyState::Staggered {
            r_mut.posture = 0.0;
            r_mut.state = EnemyState::Staggered;
            r_mut.telegraph = TelegraphKind::None;
            r_mut.state_timer = 0.0;
            self.push_popup(
                r_pos + Vec3::Y * 2.6,
                "STAGGERED! [LMB]".to_string(),
                ColorRgba::new(255, 224, 82, 255),
                true,
            );
            self.spawn_burst(
                r_pos + Vec3::Y * 1.3,
                ColorRgba::new(255, 224, 82, 255),
                18,
                8.5,
            );
        }

        if self.raiders[enemy_idx].hp <= 0.0 {
            let tier = self.raiders[enemy_idx].tier;
            self.raiders[enemy_idx].hp = 0.0;
            self.raiders[enemy_idx].state = EnemyState::Dead;
            self.raiders[enemy_idx].telegraph = TelegraphKind::None;
            let xp = get_enemy_archetype(tier).xp_reward;
            for i in 0..4 {
                if heroes[i].active {
                    self.grant_xp(heroes, i, xp);
                }
            }
            killed_tier = Some(tier);
        }
        killed_tier
    }

    pub fn resolve_incoming_hit_on_hero(
        &mut self,
        heroes: &mut [CombatHeroSlot; 4],
        hero_slot: usize,
        hit: IncomingHit,
    ) {
        if hero_slot >= 4 {
            return;
        }
        let hero_pos = heroes[hero_slot].pos;
        if heroes[hero_slot].dodge_timer > (DODGE_ROLL_DURATION - DODGE_IFRAME_SEC) {
            self.push_popup(
                hero_pos + Vec3::Y * 2.0,
                "EVADE!".to_string(),
                ColorRgba::new(148, 232, 255, 255),
                false,
            );
            return;
        }

        let sb = self.hero_states[hero_slot].skill_tree.compute_bonuses();
        if !hit.unblockable {
            if self.hero_states[hero_slot].parry_window_timer > 0.0 {
                self.hitstop_timer = IMPACT_HITSTOP_SEC;
                self.slow_mo_timer = PARRY_SLOWMO_DURATION;
                let hs = &mut self.hero_states[hero_slot];
                hs.riposte_ready_timer = RIPOSTE_WINDOW_SEC;
                hs.riposte_target_id = hit
                    .attacker_idx
                    .and_then(|i| self.raiders.get(i))
                    .map(|e| e.id);
                hs.last_anim_event = CombatAnimEvent::Parry;
                if sb.parry_mana_restore > 0.0 {
                    heroes[hero_slot].mana = (heroes[hero_slot].mana + sb.parry_mana_restore)
                        .min(heroes[hero_slot].max_mana + sb.max_mana_bonus);
                    hs.counter_cast_bonus_timer = 3.5;
                }
                heroes[hero_slot].stamina =
                    (heroes[hero_slot].stamina + 20.0).min(heroes[hero_slot].max_stamina);

                self.runes.push(GroundRuneVfx {
                    pos: hero_pos + Vec3::Y * 0.15,
                    radius: 3.4,
                    age: 0.0,
                    max_age: 0.45,
                    color: ColorRgba::new(255, 224, 98, 240),
                    kind: 4,
                });
                self.spawn_burst(
                    hero_pos + Vec3::Y * 1.25,
                    ColorRgba::new(255, 234, 118, 255),
                    26,
                    11.0,
                );
                self.push_popup(
                    hero_pos + Vec3::Y * 2.3,
                    "PARRY! [LMB RIPOSTE]".to_string(),
                    GOLD,
                    true,
                );

                if !hit.is_projectile {
                    if let Some(a_idx) = hit.attacker_idx {
                        if let Some(attacker) = self.raiders.get_mut(a_idx) {
                            attacker.posture -= attacker.max_posture * 0.72 + 24.0;
                            attacker.trigger_flash(GOLD, 0.22);
                            let a_pos = attacker.pos;
                            if attacker.posture <= 0.0 {
                                attacker.posture = 0.0;
                                attacker.state = EnemyState::Staggered;
                                attacker.telegraph = TelegraphKind::None;
                                attacker.state_timer = 0.0;
                                self.push_popup(
                                    a_pos + Vec3::Y * 2.5,
                                    "POSTURE BROKEN!".to_string(),
                                    GOLD,
                                    true,
                                );
                            } else {
                                attacker.state = EnemyState::Recover;
                                attacker.state_timer = 0.0;
                            }
                        }
                    }
                }
                return;
            }

            if self.hero_states[hero_slot].blocking
                && self.hero_states[hero_slot].guard_break_timer <= 0.0
            {
                let is_caster = matches!(
                    heroes[hero_slot].class_id,
                    HeroClassId::ElementalArcanist
                        | HeroClassId::SunCleric
                        | HeroClassId::SkaldBard
                );
                let cost = (hit.damage * 1.15) / sb.guard_stability_mult;
                if is_caster {
                    heroes[hero_slot].mana -= cost;
                    if heroes[hero_slot].mana <= 0.0 {
                        heroes[hero_slot].mana = 0.0;
                        self.hero_states[hero_slot].guard_break_timer = GUARD_BREAK_DURATION;
                    }
                } else {
                    heroes[hero_slot].stamina -= cost;
                    if heroes[hero_slot].stamina <= 0.0 {
                        heroes[hero_slot].stamina = 0.0;
                        self.hero_states[hero_slot].guard_break_timer = GUARD_BREAK_DURATION;
                    }
                }
                let broken = self.hero_states[hero_slot].guard_break_timer > 0.0;
                let chip = hit.damage * if broken { 0.55 } else { 0.18 };
                heroes[hero_slot].hp = (heroes[hero_slot].hp - chip).max(10.0);
                let text = if broken {
                    "GUARD BROKEN!"
                } else if is_caster {
                    "WARD"
                } else {
                    "BLOCK"
                };
                self.push_popup(
                    hero_pos + Vec3::Y * 1.9,
                    text.to_string(),
                    if broken {
                        RED
                    } else {
                        ColorRgba::new(148, 214, 255, 255)
                    },
                    broken,
                );
                self.spawn_burst(
                    hero_pos + Vec3::Y * 1.2,
                    ColorRgba::new(148, 214, 255, 255),
                    10,
                    5.5,
                );
                return;
            }
        }

        let taken = hit.damage
            * if self.hero_states[hero_slot].bulwark_buff_timer > 0.0 {
                0.60
            } else {
                1.0
            };
        heroes[hero_slot].hp = (heroes[hero_slot].hp - taken).max(10.0);
        heroes[hero_slot].flinch_timer = 0.28;
        self.hero_states[hero_slot].last_anim_event = CombatAnimEvent::Flinch;
        let label = if hit.unblockable {
            format!("SLAM -{}", taken as i32)
        } else {
            format!("-{}", taken as i32)
        };
        let col = if hit.unblockable {
            ColorRgba::new(255, 76, 56, 255)
        } else {
            ColorRgba::new(255, 132, 118, 255)
        };
        self.push_popup(hero_pos + Vec3::Y * 2.0, label, col, hit.unblockable);
        self.spawn_burst(
            hero_pos + Vec3::Y * 1.2,
            ColorRgba::new(255, 86, 62, 255),
            12,
            6.5,
        );
    }

    fn update_vfx(&mut self, dt: f32) {
        self.runes.retain_mut(|r| {
            r.age += dt;
            r.age < r.max_age
        });
        self.particles.retain_mut(|p| {
            p.pos += p.vel * dt;
            p.vel.y -= 12.0 * dt;
            p.life -= dt;
            p.life > 0.0
        });
        self.popups.retain_mut(|pop| {
            pop.world_pos.y += 1.4 * dt;
            pop.age += dt;
            pop.age < pop.lifetime
        });
    }

    pub fn hero_states(&self) -> &[HeroCombatState; 4] {
        &self.hero_states
    }

    pub fn hero_states_mut(&mut self) -> &mut [HeroCombatState; 4] {
        &mut self.hero_states
    }

    pub fn raiders(&self) -> &[CombatEnemy] {
        &self.raiders
    }

    pub fn raiders_mut(&mut self) -> &mut [CombatEnemy] {
        &mut self.raiders
    }

    pub fn projectiles(&self) -> &[CombatProjectile] {
        &self.projectiles
    }

    pub fn pending_aoes(&self) -> &[PendingAoeBlast] {
        &self.pending_aoes
    }

    pub fn runes(&self) -> &[GroundRuneVfx] {
        &self.runes
    }

    pub fn particles(&self) -> &[SparkParticle] {
        &self.particles
    }

    pub fn popups(&self) -> &[FloatingPopup] {
        &self.popups
    }

    pub fn hitstop_timer(&self) -> f32 {
        self.hitstop_timer
    }

    pub fn slow_mo_timer(&self) -> f32 {
        self.slow_mo_timer
    }
}
