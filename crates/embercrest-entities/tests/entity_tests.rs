use embercrest_combat::combat::{CombatEnemy, EnemyState};
use embercrest_combat::skill_tree::SkillBonuses;
use embercrest_core::config::FIXED_DT;
use embercrest_core::rig_contract::{BoneId, DrakeBoneId, HorseBoneId, SocketId};
use embercrest_core::types::AshfangTier;
use embercrest_entities::chibi_rig::{
    ChibiAnimState, ChibiRigState, DrakePoseParams, DrakeRigState, HorseRigState,
};
use embercrest_entities::enemy_ai::{step_enemy_ai, EnemyAiStepInput};
use embercrest_entities::mounts::{ActiveMount, MountStepInput, MountSystem};
use embercrest_entities::player_class::{complementary_party_classes, get_all_hero_classes};
use embercrest_world::world_gen::WorldGen;
use glam::{Quat, Vec3};

#[test]
fn humanoid_19_bone_rig_flexes_elbows_and_knees() {
    let mut rig = ChibiRigState::new();
    rig.set_anim_state(ChibiAnimState::CampfireSeated);
    for _ in 0..30 {
        rig.evaluate_pose(Vec3::ZERO, 0.0, 0.0, FIXED_DT);
    }
    let poses = rig.local_poses();
    let knee_l = poses[BoneId::KneeL as usize].local_rot;
    let elbow_l = poses[BoneId::ElbowL as usize].local_rot;
    assert!(knee_l.angle_between(Quat::IDENTITY) > 0.8);
    assert!(elbow_l.angle_between(Quat::IDENTITY) > 0.5);

    let weapon_m = rig.socket_matrix(SocketId::WeaponSocket);
    assert!(weapon_m.is_finite());
}

#[test]
fn horse_23_bone_rig_bends_mid_torso_on_turns() {
    let mut left = HorseRigState::new();
    let mut right = HorseRigState::new();
    for _ in 0..20 {
        left.evaluate(Vec3::ZERO, 0.0, 12.0, -1.5, FIXED_DT);
        right.evaluate(Vec3::ZERO, 0.0, 12.0, 1.5, FIXED_DT);
    }
    let ql = left.local_poses()[HorseBoneId::MidTorso as usize].local_rot;
    let qr = right.local_poses()[HorseBoneId::MidTorso as usize].local_rot;
    assert!(ql.angle_between(qr) > 0.25);
    assert!(left.rider_seat_matrix().is_finite());
}

#[test]
fn drake_37_bone_rig_articulates_neck_jaw_tail_wings_and_torso() {
    let mut rig = DrakeRigState::new();
    for _ in 0..30 {
        rig.evaluate(DrakePoseParams {
            pos: Vec3::new(0.0, 15.0, 0.0),
            yaw: 0.2,
            pitch: 0.1,
            bank_roll: 0.35,
            speed: 22.0,
            turn_rate: 1.4,
            airborne: true,
            drakefire_active: true,
            dt: FIXED_DT,
        });
    }
    let poses = rig.local_poses();
    assert!(
        poses[DrakeBoneId::MidTorso as usize]
            .local_rot
            .angle_between(Quat::IDENTITY)
            > 0.15
    );
    assert!(
        poses[DrakeBoneId::Jaw as usize]
            .local_rot
            .angle_between(Quat::IDENTITY)
            > 0.35
    );
    assert!(
        poses[DrakeBoneId::WingElbowL as usize]
            .local_rot
            .angle_between(Quat::IDENTITY)
            > 0.01
    );
    assert!(
        poses[DrakeBoneId::WingFinger2R as usize]
            .local_rot
            .angle_between(Quat::IDENTITY)
            > 0.1
    );
    assert!(
        poses[DrakeBoneId::Tail1 as usize].local_rot
            != poses[DrakeBoneId::FlameTip as usize].local_rot
    );
}

#[test]
fn six_classes_and_enemy_ai_and_drake_taming() {
    let classes = get_all_hero_classes();
    assert_eq!(classes.len(), 6);
    assert_eq!(complementary_party_classes(classes[0].id).len(), 3);

    let mut boar = CombatEnemy::create(10, 0, AshfangTier::DreadBoarOutrider, Vec3::ZERO, 0.0);
    let inp = EnemyAiStepInput {
        target_slot: 0,
        target_pos: Vec3::new(0.0, 0.0, 12.0),
        has_target: true,
        global_time: 1.0,
        dt: FIXED_DT,
    };
    boar.attack_cooldown = 0.0;
    step_enemy_ai(&mut boar, &inp, |_, _| 0.0);
    step_enemy_ai(&mut boar, &inp, |_, _| 0.0);
    assert_eq!(boar.state, EnemyState::Charging);

    let world = WorldGen::default();
    let mut mounts = MountSystem::new();
    let pit = Vec3::new(100.0, world.sample_height(100.0, 100.0), 100.0);
    mounts.init(pit);
    assert_eq!(mounts.pylons_remaining(), 3);
    let toast = mounts.damage_chain_pylons(pit, 15.0, 100.0);
    assert!(toast.is_some());
    assert!(mounts.drake_freed());
    assert!(mounts.try_tame_freed_drake(pit).is_some());
    assert!(mounts.toggle_sky_drake(pit, 0.0));
    assert_eq!(mounts.active_mount(), ActiveMount::SkyDrake);

    let out = mounts.update(
        &MountStepInput {
            move_z: 1.0,
            ascend_held: true,
            drakefire_active: true,
            dt: 0.25,
            ..MountStepInput::default()
        },
        &SkillBonuses::default(),
        &world,
    );
    assert!(mounts.is_airborne());
    assert!(out.rider_pos.y > pit.y + 2.0);
}
