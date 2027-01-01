use embercrest_app::audio_mixer::SoftwareMixer;
use embercrest_app::game_state::{AppScreen, GameState};
use embercrest_app::touch::{TouchController, TouchPointSample};
use embercrest_audio::engine::{AudioBackend, AudioBusKind};
use embercrest_audio::synth::PcmBuffer;
use embercrest_combat::combat::CombatInput;
use embercrest_core::input::PlayerInputFrame;
use embercrest_core::rig_contract::HeroClassId;
use embercrest_core::types::WeaponId;

#[test]
fn touch_controller_multi_touch_and_right_cam_stick() {
    let mut tc = TouchController::new();
    assert!(!tc.is_visible());
    assert!(tc.toggle_manual_override());
    assert!(tc.is_visible());

    let w = 1280.0;
    let h = 720.0;
    // Left joystick at (120, 590), Right CAM stick at (1000, 500), Attack button at (1178, 610).
    let frame1 = [
        TouchPointSample {
            id: 1,
            x: 156.0,
            y: 554.0,
        },
        TouchPointSample {
            id: 2,
            x: 1030.0,
            y: 486.0,
        },
        TouchPointSample {
            id: 3,
            x: 1178.0,
            y: 610.0,
        },
    ];
    let out1 = tc.update(&frame1, w, h, false, 1.0 / 60.0);
    assert!(out1.move_x > 0.25);
    assert!(out1.move_z > 0.25);
    assert!(out1.cam_delta_yaw.abs() > 0.001);
    assert!(out1.attack_pressed);

    // Next frame keeps fingers 1 & 2 down while releasing 3.
    let frame2 = [frame1[0], frame1[1]];
    let out2 = tc.update(&frame2, w, h, false, 1.0 / 60.0);
    assert!(out2.move_x > 0.25);
    assert!(!out2.attack_pressed);

    // Quick parry tap (< 0.18s) at parry button (1084, 622).
    let parry_down = [TouchPointSample {
        id: 4,
        x: 1084.0,
        y: 622.0,
    }];
    let p_out = tc.update(&parry_down, w, h, false, 0.04);
    assert!(p_out.parry_tap_pressed);
    assert!(p_out.block_held);
    let p_rel = tc.update(&[], w, h, false, 0.04);
    assert!(p_rel.parry_tap_pressed);
}

#[test]
fn game_state_campfire_step_and_save_roundtrip() {
    let mut gs = GameState::new_headless();
    assert_eq!(gs.screen, AppScreen::CampfireSelect);

    gs.select_class_and_begin(HeroClassId::DuelistStriker);
    assert_eq!(gs.screen, AppScreen::Exploring);
    assert_eq!(gs.party.slots()[0].class_id, HeroClassId::DuelistStriker);

    let on = gs.toggle_ai_party();
    assert!(on);
    assert!(gs.party.has_ai_companions());

    let mut frame = PlayerInputFrame {
        tick: 1,
        slot_index: 0,
        class_id: HeroClassId::DuelistStriker as u8,
        move_x: 0,
        move_z: PlayerInputFrame::quantize_axis(1.0),
        aim_yaw_deg10: 0,
        aim_pitch_deg10: 0,
        action_bits: 0,
        state_checksum: 0,
    };
    let start_pos = gs.party.slots()[0].pos;
    for i in 0..10 {
        frame.tick = i;
        gs.step(&frame, &CombatInput::default(), 1.0 / 60.0);
    }
    let moved_pos = gs.party.slots()[0].pos;
    assert!((moved_pos.z - start_pos.z).abs() > 0.2);

    gs.equip_weapon(WeaponId::Greatsword);
    gs.story.add_gold(125);
    let json = gs.quick_save_json().expect("save json");

    let mut loaded = GameState::new_headless();
    loaded.quick_load_json(&json).expect("load json");
    assert_eq!(loaded.screen, AppScreen::Exploring);
    assert_eq!(loaded.selected_class, HeroClassId::DuelistStriker);
    assert_eq!(loaded.combat.hero_states()[0].weapon_id, WeaponId::Greatsword);
    assert_eq!(loaded.story.gold(), gs.story.gold());
}

#[test]
fn software_mixer_mixes_buses_and_respects_mute() {
    let mut mixer = SoftwareMixer::new(22_050);
    assert!(!mixer.is_unlocked());
    mixer.unlock_on_gesture();
    assert!(mixer.is_unlocked());

    let music = PcmBuffer {
        sample_rate: 22_050,
        samples: vec![0.4, -0.4, 0.4, -0.4],
    };
    let sfx = PcmBuffer {
        sample_rate: 22_050,
        samples: vec![0.8, 0.8],
    };
    mixer.set_bus_volume(AudioBusKind::Music, 0.5);
    mixer.set_bus_volume(AudioBusKind::Sfx, 1.0);
    mixer.play_buffer(AudioBusKind::Music, &music, true);
    mixer.play_buffer(AudioBusKind::Sfx, &sfx, false);
    assert_eq!(mixer.active_voice_count(), 2);

    let mut out = [0.0f32; 6];
    mixer.mix_mono(&mut out);
    // Clamped within [-0.98, 0.98], sample 0 combines 0.4*0.5 + 0.8*1.0 = 1.0 -> 0.98.
    assert!((out[0] - 0.98).abs() < 1e-4);
    assert!(out.iter().all(|&s| (-0.98..=0.98).contains(&s)));
    // One-shot SFX finished, looping music stays active.
    assert_eq!(mixer.active_voice_count(), 1);

    mixer.set_master_mute(true);
    mixer.mix_mono(&mut out);
    assert!(out.iter().all(|&s| s == 0.0));
}

#[test]
fn storage_roundtrip_desktop() {
    let tmp = std::env::temp_dir().join("embercrest_phase7_test_save.json");
    let path = tmp.to_string_lossy().to_string();
    let payload = r#"{"version":"1.1.1","gold":420}"#;
    embercrest_app::storage::save_string(&path, payload).expect("save_string");
    let loaded = embercrest_app::storage::load_string(&path).expect("load_string");
    assert_eq!(loaded, payload);
    let _ = std::fs::remove_file(&tmp);
}

#[test]
fn web_balanced_tier_is_valid_for_wasm() {
    let cfg = embercrest_core::config::get_quality_config(
        embercrest_core::config::GraphicsTier::MobileWebBalanced,
    );
    assert_eq!(cfg.shadow_resolution, 1024);
    assert!(cfg.fxaa_enabled);
    assert!(cfg.draw_distance >= 200.0);
}

#[test]
fn software_mixer_interleaved_resampling() {
    let mut mixer = SoftwareMixer::new(22_050);
    let tone = PcmBuffer {
        sample_rate: 22_050,
        samples: vec![0.5; 64],
    };
    mixer.set_bus_volume(AudioBusKind::Sfx, 1.0);
    mixer.play_buffer(AudioBusKind::Sfx, &tone, true);

    // Stereo 44.1 kHz output (2x device rate).
    let mut stereo = [0.0f32; 32];
    mixer.mix_into_interleaved(&mut stereo, 2, 44_100);
    assert!(stereo.iter().all(|&s| (s - 0.5).abs() < 1e-4));
}

#[test]
fn software_mixer_seamless_across_callbacks() {
    let mut mixer = SoftwareMixer::new(22_050);
    let ramp: Vec<f32> = (0..100).map(|i| (i as f32 / 100.0) * 0.5).collect();
    let buf = PcmBuffer {
        sample_rate: 22_050,
        samples: ramp,
    };
    mixer.set_bus_volume(AudioBusKind::Sfx, 1.0);
    mixer.play_buffer(AudioBusKind::Sfx, &buf, true);

    let mut a = [0.0f32; 32];
    let mut b = [0.0f32; 32];
    mixer.mix_into_interleaved(&mut a, 1, 48_000);
    mixer.mix_into_interleaved(&mut b, 1, 48_000);
    // Continuous fractional phase means first sample of callback B continues smoothly after A.
    let diff = (b[0] - a[31]).abs();
    assert!(diff < 0.02, "expected smooth callback handoff, got diff={diff}");
}
