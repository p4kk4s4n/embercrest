use embercrest_coop::party::{PartySession, PartySlotMode};
use embercrest_core::config::FIXED_DT;
use embercrest_core::input::{ActionBits, PlayerInputFrame};
use embercrest_core::rig_contract::HeroClassId;
use glam::Vec3;

#[test]
fn party_session_spawns_ai_companions_and_follows_leader() {
    let mut party = PartySession::new();
    party.init_solo(HeroClassId::VanguardKnight, Vec3::ZERO, 0.0);
    assert!(!party.has_ai_companions());
    assert_eq!(party.slots()[0].mode, PartySlotMode::LocalPlayer);
    assert_eq!(party.slots()[1].mode, PartySlotMode::Open);

    assert!(party.toggle_ai_companions());
    for i in 1..4 {
        assert_eq!(party.slots()[i].mode, PartySlotMode::AiCompanion);
    }

    let flat = |_x: f32, _z: f32| 0.0;
    let mut frame = PlayerInputFrame {
        tick: 1,
        slot_index: 0,
        class_id: HeroClassId::VanguardKnight as u8,
        move_z: PlayerInputFrame::quantize_axis(1.0),
        ..PlayerInputFrame::default()
    };
    frame.set_actions(ActionBits::DODGE);
    party.apply_input_frame(&frame, &flat, FIXED_DT);
    assert!(party.slots()[0].pos.z > 0.1);

    // Pressing Right (+move_x) while facing +Z (yaw=0) turns clockwise toward -X in RH Y-up.
    let mut right_frame = PlayerInputFrame {
        tick: 2,
        slot_index: 0,
        class_id: HeroClassId::VanguardKnight as u8,
        move_x: PlayerInputFrame::quantize_axis(1.0),
        ..PlayerInputFrame::default()
    };
    let prev_x = party.slots()[0].pos.x;
    right_frame.set_actions(ActionBits::NONE);
    party.apply_input_frame(&right_frame, &flat, FIXED_DT);
    assert!(party.slots()[0].pos.x < prev_x);

    // Move leader far ahead and step AI companions.
    party.slots_mut()[0].pos = Vec3::new(0.0, 0.0, 20.0);
    let ai_start_z = party.slots()[1].pos.z;
    for t in 0..30u32 {
        party.update_ai_companions(&flat, t, FIXED_DT);
    }
    assert!(party.slots()[1].pos.z > ai_start_z + 1.0);
}

#[cfg(not(target_arch = "wasm32"))]
#[test]
fn coop_net_stub_udp_loopback_roundtrip() {
    use embercrest_coop::net::CoopNetStub;

    let mut host = CoopNetStub::new();
    assert!(host.bind_host(0));
    let port = host.port();
    assert!(port > 0);

    let mut client = CoopNetStub::new();
    assert!(client.connect_peer("127.0.0.1", port));

    let mut sent = PlayerInputFrame {
        tick: 77,
        slot_index: 1,
        class_id: HeroClassId::SunCleric as u8,
        move_x: PlayerInputFrame::quantize_axis(0.5),
        ..PlayerInputFrame::default()
    };
    sent.set_actions(ActionBits::PARRY_TAP);
    assert!(client.send_frame(&sent));

    let mut received = None;
    for _ in 0..10 {
        if let Some(f) = host.poll_frame() {
            received = Some(f);
            break;
        }
        std::thread::sleep(std::time::Duration::from_millis(5));
    }
    assert_eq!(received, Some(sent));
}
