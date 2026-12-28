use embercrest_core::config::{get_quality_config, GraphicsTier, APP_VERSION};
use embercrest_core::input::{fnv1a_32, ActionBits, PlayerInputFrame};
use embercrest_core::math::{
    eval_bicubic_bezier_normal, eval_bicubic_bezier_patch, eval_catmull_rom, eval_cubic_bezier,
    fbm_2d, ray_intersect_aabb, ray_intersect_sphere, Rng, SpringDamper, SpringDamper3,
};
use embercrest_core::rig_contract::{
    BoneId, DrakeBoneId, HeroClassId, HorseBoneId, SocketId, BONE_COUNT, DRAKE_BONE_COUNT,
    HERO_CLASS_COUNT, HORSE_BONE_COUNT, SOCKET_COUNT,
};
use embercrest_core::updater::{AutoUpdater, UpdateStatus};
use glam::{Vec2, Vec3};

#[test]
fn player_input_frame_is_20_bytes_and_roundtrips() {
    assert_eq!(std::mem::size_of::<PlayerInputFrame>(), 20);

    let mut frame = PlayerInputFrame {
        tick: 123_456,
        slot_index: 2,
        class_id: HeroClassId::SunCleric as u8,
        move_x: PlayerInputFrame::quantize_axis(-0.75),
        move_z: PlayerInputFrame::quantize_axis(1.0),
        aim_yaw_deg10: PlayerInputFrame::quantize_angle_deg10(1.25),
        aim_pitch_deg10: PlayerInputFrame::quantize_angle_deg10(-0.35),
        action_bits: 0,
        state_checksum: fnv1a_32(b"embercrest"),
    };
    frame.set_actions(ActionBits::ATTACK | ActionBits::PARRY_TAP | ActionBits::FLASK);

    let bytes = frame.serialize();
    let decoded = PlayerInputFrame::deserialize(&bytes);
    assert_eq!(frame, decoded);
    assert!(decoded.actions().contains(ActionBits::ATTACK));
    assert!(decoded.actions().contains(ActionBits::PARRY_TAP));
    assert!(decoded.actions().contains(ActionBits::FLASK));
    assert!(!decoded.actions().contains(ActionBits::DRAGON));

    let mx = PlayerInputFrame::dequantize_axis(decoded.move_x);
    let mz = PlayerInputFrame::dequantize_axis(decoded.move_z);
    assert!((mx + 0.75).abs() < 0.001);
    assert!((mz - 1.0).abs() < 0.001);

    let yaw = PlayerInputFrame::dequantize_angle_deg10(decoded.aim_yaw_deg10);
    assert!((yaw - 1.25).abs() < 0.005);
}

#[test]
fn action_bits_match_architecture_contract() {
    assert_eq!(ActionBits::NONE.bits(), 0);
    assert_eq!(ActionBits::ATTACK.bits(), 1);
    assert_eq!(ActionBits::PARRY_TAP.bits(), 1 << 6);
    assert_eq!(ActionBits::DODGE.bits(), 1 << 7);
    assert_eq!(ActionBits::HORSE.bits(), 1 << 8);
    assert_eq!(ActionBits::DRAGON.bits(), 1 << 9);
    assert_eq!(ActionBits::INTERACT.bits(), 1 << 12);
    assert_eq!(ActionBits::RIPOSTE.bits(), 1 << 13);
    assert_eq!(ActionBits::FLASK.bits(), 1 << 14);
}

#[test]
fn rng_is_deterministic_and_bounded() {
    let mut a = Rng::new(0xDEAD_BEEF_CAFE_BABE);
    let mut b = Rng::new(0xDEAD_BEEF_CAFE_BABE);
    for _ in 0..64 {
        assert_eq!(a.next_u32(), b.next_u32());
        let f = a.float01();
        let _ = b.float01();
        assert!((0.0..1.0).contains(&f));
        let r = a.range(-10.0, 25.0);
        let _ = b.range(-10.0, 25.0);
        assert!((-10.0..=25.0).contains(&r));
        let ri = a.range_int(3, 9);
        let _ = b.range_int(3, 9);
        assert!((3..=9).contains(&ri));
    }
}

#[test]
fn spring_dampers_converge_to_target() {
    let mut s = SpringDamper::new(0.0);
    for _ in 0..180 {
        s.update(10.0, 8.0, 1.0 / 60.0);
    }
    assert!((s.value - 10.0).abs() < 0.01);

    let mut s3 = SpringDamper3::new(Vec3::ZERO);
    let target = Vec3::new(3.0, -4.0, 7.0);
    for _ in 0..180 {
        s3.update(target, 8.0, 1.0 / 60.0);
    }
    assert!((s3.value() - target).length() < 0.02);
}

#[test]
fn splines_and_bezier_patch_evaluate_cleanly() {
    let cr = eval_catmull_rom(
        Vec2::new(-1.0, 0.0),
        Vec2::new(0.0, 0.0),
        Vec2::new(1.0, 0.0),
        Vec2::new(2.0, 0.0),
        0.5,
    );
    assert!((cr - Vec2::new(0.5, 0.0)).length() < 1e-5);

    let bz = eval_cubic_bezier(
        Vec3::new(0.0, 0.0, 0.0),
        Vec3::new(0.0, 1.0, 0.0),
        Vec3::new(1.0, 1.0, 0.0),
        Vec3::new(1.0, 0.0, 0.0),
        0.5,
    );
    assert!((bz.x - 0.5).abs() < 1e-5);
    assert!((bz.y - 0.75).abs() < 1e-5);

    let mut ctrl = [[Vec3::ZERO; 4]; 4];
    for (i, row) in ctrl.iter_mut().enumerate() {
        for (j, cell) in row.iter_mut().enumerate() {
            *cell = Vec3::new(i as f32, j as f32, 0.0);
        }
    }
    let p = eval_bicubic_bezier_patch(&ctrl, 0.5, 0.5);
    let n = eval_bicubic_bezier_normal(&ctrl, 0.5, 0.5);
    assert!((p - Vec3::new(1.5, 1.5, 0.0)).length() < 1e-4);
    assert!((n.length() - 1.0).abs() < 1e-5);
    assert!(n.z.abs() > 0.99);
}

#[test]
fn fbm_noise_is_deterministic_and_normalized() {
    for i in 0..32 {
        let x = i as f32 * 0.37;
        let z = i as f32 * -0.53;
        let v1 = fbm_2d(x, z, 42, 5);
        let v2 = fbm_2d(x, z, 42, 5);
        assert!((v1 - v2).abs() < 1e-6);
        assert!((0.0..=1.0).contains(&v1));
    }
}

#[test]
fn ray_intersections_hit_and_miss() {
    let hit_s = ray_intersect_sphere(Vec3::ZERO, Vec3::Z, Vec3::new(0.0, 0.0, 5.0), 1.0, 20.0);
    assert_eq!(hit_s, Some(4.0));
    let miss_s = ray_intersect_sphere(Vec3::ZERO, Vec3::Z, Vec3::new(5.0, 0.0, 5.0), 1.0, 20.0);
    assert_eq!(miss_s, None);

    let hit_b = ray_intersect_aabb(
        Vec3::ZERO,
        Vec3::Z,
        Vec3::new(-1.0, -1.0, 4.0),
        Vec3::new(1.0, 1.0, 6.0),
        20.0,
    );
    assert_eq!(hit_b, Some(4.0));
    let miss_b = ray_intersect_aabb(
        Vec3::ZERO,
        Vec3::Z,
        Vec3::new(3.0, -1.0, 4.0),
        Vec3::new(5.0, 1.0, 6.0),
        20.0,
    );
    assert_eq!(miss_b, None);
}

#[test]
fn rig_contract_is_acyclic_and_complete() {
    assert_eq!(BoneId::ALL.len(), BONE_COUNT);
    assert_eq!(BONE_COUNT, 19);
    assert_eq!(HorseBoneId::ALL.len(), HORSE_BONE_COUNT);
    assert_eq!(HORSE_BONE_COUNT, 23);
    assert_eq!(DrakeBoneId::ALL.len(), DRAKE_BONE_COUNT);
    assert_eq!(DRAKE_BONE_COUNT, 37);
    assert_eq!(SocketId::ALL.len(), SOCKET_COUNT);
    assert_eq!(HeroClassId::ALL.len(), HERO_CLASS_COUNT);

    for bone in BoneId::ALL {
        let mut cur = bone;
        let mut steps = 0;
        while let Some(parent) = cur.parent() {
            cur = parent;
            steps += 1;
            assert!(steps <= BONE_COUNT, "cycle detected in BoneId hierarchy");
        }
        assert_eq!(cur, BoneId::Root);
    }

    for bone in HorseBoneId::ALL {
        let mut cur = bone;
        let mut steps = 0;
        while let Some(parent) = cur.parent() {
            cur = parent;
            steps += 1;
            assert!(steps <= HORSE_BONE_COUNT, "cycle in HorseBoneId hierarchy");
        }
        assert_eq!(cur, HorseBoneId::Root);
    }

    for bone in DrakeBoneId::ALL {
        let mut cur = bone;
        let mut steps = 0;
        while let Some(parent) = cur.parent() {
            cur = parent;
            steps += 1;
            assert!(steps <= DRAKE_BONE_COUNT, "cycle in DrakeBoneId hierarchy");
        }
        assert_eq!(cur, DrakeBoneId::Pelvis);
    }

    assert_eq!(SocketId::WeaponSocket.host_bone(), BoneId::HandR);
    assert_eq!(SocketId::OffhandSocket.host_bone(), BoneId::HandL);
    assert_eq!(SocketId::HeadgearSocket.host_bone(), BoneId::Head);
    assert_eq!(HeroClassId::from_u8(5), HeroClassId::SkaldBard);
    assert_eq!(HeroClassId::from_u8(99), HeroClassId::VanguardKnight);
}

#[test]
fn quality_configs_match_expected_tiers() {
    assert_eq!(APP_VERSION, "1.1.1");
    let desk = get_quality_config(GraphicsTier::DesktopHigh);
    let mob = get_quality_config(GraphicsTier::MobileWebBalanced);
    assert_eq!(desk.shadow_resolution, 2048);
    assert!(desk.use_msaa_hint);
    assert_eq!(mob.shadow_resolution, 1024);
    assert!(!mob.use_msaa_hint);
}

#[test]
fn auto_updater_semver_and_json_parsing() {
    assert!(AutoUpdater::is_newer_version("1.1.2", "1.1.1"));
    assert!(AutoUpdater::is_newer_version("v1.2.0", "1.1.9"));
    assert!(AutoUpdater::is_newer_version("2.0.0", "v1.9.9"));
    assert!(!AutoUpdater::is_newer_version("v1.1.1", "1.1.1"));
    assert!(!AutoUpdater::is_newer_version("1.0.9", "1.1.1"));
    assert_eq!(
        AutoUpdater::extract_json_string_field("{\"tag_name\":\"v1.3.2\"}", "tag_name").as_deref(),
        Some("v1.3.2")
    );
    assert_eq!(
        AutoUpdater::extract_json_string_field("{\"version\": \"2.0.1\"}", "version").as_deref(),
        Some("2.0.1")
    );

    let mut updater = AutoUpdater::new("1.1.1");
    assert_eq!(updater.status(), UpdateStatus::Idle);
    updater.apply_check_result(Some("1.2.0".to_string()));
    assert!(updater.has_update());
    assert!(updater.pending_install());
}
