use embercrest_audio::cuesheet::{WeaponCueSheet, WeaponTakeKind};
use embercrest_audio::engine::{AudioBusKind, AudioManager, NullAudioBackend};
use embercrest_audio::manifest::{AmbienceId, MusicTrackId, SfxId};
use embercrest_audio::profile::{VoiceRegister, AUDIO_PROFILE};
use embercrest_audio::synth::{
    decode_ogg_mono, generate_ambience_loop, generate_music_loop, generate_sfx,
    generate_voice_blip,
};
use embercrest_core::config::AUDIO_SAMPLE_RATE;
use embercrest_core::types::WeaponId;

#[test]
fn audio_profile_invariants_hold() {
    assert!((105.0..=135.0).contains(&AUDIO_PROFILE.tempo.bpm));
    assert!(AUDIO_PROFILE.combat_rms > AUDIO_PROFILE.ambient_rms * 1.15);
    assert!(AUDIO_PROFILE.enemy_voice.base_f0_hz < AUDIO_PROFILE.npc_voice.base_f0_hz);
    assert!(AUDIO_PROFILE.npc_voice.base_f0_hz < AUDIO_PROFILE.hero_voice.base_f0_hz);
}

#[test]
fn procedural_buffers_are_clean_and_seamless() {
    for track in MusicTrackId::ALL {
        let buf = generate_music_loop(track, AUDIO_SAMPLE_RATE);
        assert!(buf.rms() > 0.01);
        assert!(buf.is_finite());
        assert!(buf.peak() <= 0.99);
        assert!(buf.loop_discontinuity() < 0.02);
    }
    for amb in AmbienceId::ALL {
        let buf = generate_ambience_loop(amb, AUDIO_SAMPLE_RATE);
        assert!(buf.rms() > 0.01);
        assert!(buf.is_finite());
        assert!(buf.peak() <= 0.99);
        assert!(buf.loop_discontinuity() < 0.02);
    }
    for sfx in SfxId::ALL {
        let buf = generate_sfx(sfx, AUDIO_SAMPLE_RATE);
        assert!(buf.rms() > 0.01);
        assert!(buf.is_finite());
        assert!(buf.peak() <= 0.99);
    }
    for reg in VoiceRegister::ALL {
        let buf = generate_voice_blip(reg, 7, AUDIO_SAMPLE_RATE);
        assert!(buf.rms() > 0.01);
        assert!(buf.is_finite());
        assert!(buf.peak() <= 0.99);
    }
}

#[cfg(not(target_arch = "wasm32"))]
#[test]
fn real_cuesheet_and_ogg_assets_load_with_placeholders() {
    let csv = std::fs::read_to_string("../../assets/audio/sfx/9weapons_36takes_cuesheet.csv")
        .expect("read weapon cuesheet CSV");
    let sheet = WeaponCueSheet::parse_csv(&csv).expect("parse cuesheet");
    assert_eq!(sheet.entries().len(), 36);
    assert!(sheet
        .get_cue(WeaponId::RunedWarHammer, WeaponTakeKind::ParryBlock)
        .is_some());

    let ogg_bytes = std::fs::read("../../assets/audio/sfx/9weapons_36takes.ogg")
        .expect("read weapon atlas ogg");
    let atlas = decode_ogg_mono(&ogg_bytes).expect("decode weapon atlas ogg");
    assert!(atlas.rms() > 0.005);
    let cue = sheet
        .get_cue(WeaponId::BroadswordAndShield, WeaponTakeKind::Primary)
        .expect("broadsword primary cue");
    let slice = atlas.slice_seconds(cue.start_sec, cue.end_sec);
    assert!(!slice.is_empty());
    assert!(slice.is_finite());

    let mut mgr = AudioManager::new();
    mgr.load_from_asset_root("../..");
    let (ogg_count, atlas_slices, placeholders) = mgr.asset_source_counts();
    assert_eq!(ogg_count, 3);
    assert_eq!(atlas_slices, 36);
    assert!(placeholders > 0);

    let mut backend = NullAudioBackend::default();
    mgr.set_music_track(MusicTrackId::Combat, &mut backend);
    mgr.play_weapon_sfx(WeaponId::Greatsword, WeaponTakeKind::Finisher, &mut backend);
    assert_eq!(backend.played.len(), 2);
    assert_eq!(backend.played[0].0, AudioBusKind::Music);
    assert_eq!(backend.played[1].0, AudioBusKind::Sfx);
}
