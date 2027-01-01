use std::f32::consts::PI;

use embercrest_combat::combat::{
    check_malakor_phase_transition, check_shield_brute_block, CombatEnemy, CombatHeroSlot,
    CombatInput, CombatSystem, IncomingHit,
};
use embercrest_combat::skill_tree::SkillTree;
use embercrest_combat::weapons::{get_all_weapons, get_weapon_def};
use embercrest_core::config::{DODGE_ROLL_DURATION, FIXED_DT, IMPACT_HITSTOP_SEC};
use embercrest_core::rig_contract::HeroClassId;
use embercrest_core::types::{AshfangTier, WeaponId};
use glam::Vec3;

fn solo_party() -> [CombatHeroSlot; 4] {
    let mut heroes = [CombatHeroSlot::default(); 4];
    heroes[0] = CombatHeroSlot {
        active: true,
        class_id: HeroClassId::VanguardKnight,
        pos: Vec3::ZERO,
        yaw: PI,
        hp: 180.0,
        max_hp: 180.0,
        stamina: 120.0,
        max_stamina: 120.0,
        mana: 80.0,
        max_mana: 80.0,
        level: 1,
        dodge_timer: 0.0,
        flinch_timer: 0.0,
    };
    heroes
}

#[test]
fn weapon_catalog_has_all_nine_weapons() {
    assert_eq!(get_all_weapons().len(), 9);
    assert!(
        get_weapon_def(WeaponId::PolearmHalberd).reach
            > get_weapon_def(WeaponId::TwinCurvedSabers).reach
    );
    assert!(
        get_weapon_def(WeaponId::RunedWarHammer).posture_damage
            > get_weapon_def(WeaponId::BroadswordAndShield).posture_damage
    );
}

#[test]
fn timed_parry_block_crimson_and_dodge_iframes() {
    let mut heroes = solo_party();
    let mut combat = CombatSystem::new();
    combat.init_for_party(&heroes);
    combat.spawn_training_raiders(Vec3::new(0.0, 0.0, -2.5), |_, _| 0.0);

    let tap_parry = CombatInput {
        parry_tap_pressed: true,
        block_held: true,
        ..CombatInput::default()
    };
    combat.step_hero_inputs(&mut heroes, 0, &tap_parry, FIXED_DT);

    let hp_before = heroes[0].hp;
    let posture_before = combat.raiders()[0].posture;
    combat.resolve_incoming_hit_on_hero(
        &mut heroes,
        0,
        IncomingHit {
            attacker_idx: Some(0),
            damage: 24.0,
            unblockable: false,
            is_projectile: false,
        },
    );
    assert!((heroes[0].hp - hp_before).abs() < 0.01);
    assert!(combat.slow_mo_timer() > 0.0);
    assert!(combat.hitstop_timer() >= IMPACT_HITSTOP_SEC - 0.001);
    assert!(combat.hero_states()[0].riposte_ready_timer > 0.0);
    assert!(combat.raiders()[0].posture < posture_before);

    // Crimson unblockable slam bypasses active block.
    combat.hero_states_mut()[0].parry_window_timer = 0.0;
    combat.hero_states_mut()[0].blocking = true;
    combat.resolve_incoming_hit_on_hero(
        &mut heroes,
        0,
        IncomingHit {
            attacker_idx: Some(0),
            damage: 30.0,
            unblockable: true,
            is_projectile: false,
        },
    );
    assert!(heroes[0].hp < hp_before - 20.0);

    // Dodge-roll i-frames evade crimson unblockable slam.
    let hp_before_dodge = heroes[0].hp;
    heroes[0].dodge_timer = DODGE_ROLL_DURATION;
    combat.resolve_incoming_hit_on_hero(
        &mut heroes,
        0,
        IncomingHit {
            attacker_idx: Some(0),
            damage: 30.0,
            unblockable: true,
            is_projectile: false,
        },
    );
    assert!((heroes[0].hp - hp_before_dodge).abs() < 0.01);
}

#[test]
fn skill_tree_all_three_branches_unlock_and_apply_bonuses() {
    let mut tree = SkillTree::new();
    let mut sp = 12;
    assert!(tree.unlock(0, &mut sp) && tree.unlock(1, &mut sp) && tree.unlock(2, &mut sp));
    assert!(tree.unlock(3, &mut sp) && tree.unlock(4, &mut sp) && tree.unlock(5, &mut sp));
    assert!(tree.unlock(6, &mut sp) && tree.unlock(7, &mut sp) && tree.unlock(8, &mut sp));
    assert_eq!(sp, 0);

    let b = tree.compute_bonuses();
    assert!(b.melee_damage_mult > 1.14);
    assert!(b.parry_window_bonus >= 0.049);
    assert!(b.parry_mana_restore >= 24.0);
    assert!(b.drake_breath_dmg_mult > 1.29);
    assert!(b.mount_stamina_mult > 1.24);

    let mask = tree.unlocked_mask();
    let mut restored = SkillTree::new();
    restored.set_unlocked_mask(mask);
    assert_eq!(restored.unlocked_mask(), mask);
}

#[test]
fn shield_brute_and_malakor_phase_transition() {
    let brute = CombatEnemy::create(1, 0, AshfangTier::IronhideShieldBrute, Vec3::ZERO, 0.0);
    assert!(check_shield_brute_block(
        &brute,
        Vec3::new(0.0, 0.0, 2.0),
        false,
        false
    ));
    assert!(!check_shield_brute_block(
        &brute,
        Vec3::new(0.0, 0.0, 2.0),
        true,
        false
    ));
    assert!(!check_shield_brute_block(
        &brute,
        Vec3::new(0.0, 0.0, -2.0),
        false,
        false
    ));

    let mut boss = CombatEnemy::create(2, 1, AshfangTier::WarlordMalakor, Vec3::ZERO, 0.0);
    assert_eq!(boss.boss_phase, 1);
    assert!(!check_malakor_phase_transition(&mut boss));
    boss.hp = boss.max_hp * 0.48;
    assert!(check_malakor_phase_transition(&mut boss));
    assert_eq!(boss.boss_phase, 2);
    assert!(boss.enraged);
}
