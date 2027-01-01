use serde::{Deserialize, Serialize};

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct TempoProfile {
    pub bpm: f32,
    pub beat_interval_sec: f32,
    pub bar_duration_sec: f32,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct MixBandGains {
    pub sub_bass: f32,
    pub low_mid_warmth: f32,
    pub presence_voice: f32,
    pub bright_harmonics: f32,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct SfxEnvelopeParams {
    pub sword_attack_sec: f32,
    pub sword_decay_sec: f32,
    pub parry_ping_hz: f32,
    pub parry_decay_sec: f32,
    pub spell_swell_sec: f32,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct VoiceRegisterProfile {
    pub base_f0_hz: f32,
    pub pitch_spread_hz: f32,
    pub syllable_rate_hz: f32,
    pub formant_brightness: f32,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct AudioCalibrationProfile {
    pub analyzed_from_file: bool,
    pub source_checksum: u32,
    pub tempo: TempoProfile,
    pub ambient_rms: f32,
    pub combat_rms: f32,
    pub crest_factor: f32,
    pub zero_crossing_rate: f32,
    pub bands: MixBandGains,
    pub sfx: SfxEnvelopeParams,
    pub hero_voice: VoiceRegisterProfile,
    pub npc_voice: VoiceRegisterProfile,
    pub enemy_voice: VoiceRegisterProfile,
}

/// Ported baseline profile from `src/audio/AudioProfile.hpp`.
pub const AUDIO_PROFILE: AudioCalibrationProfile = AudioCalibrationProfile {
    analyzed_from_file: false,
    source_checksum: 0xE3B3_6A01,
    tempo: TempoProfile {
        bpm: 120.0,
        beat_interval_sec: 0.50,
        bar_duration_sec: 2.00,
    },
    ambient_rms: 0.085,
    combat_rms: 0.245,
    crest_factor: 4.20,
    zero_crossing_rate: 0.082,
    bands: MixBandGains {
        sub_bass: 0.28,
        low_mid_warmth: 0.34,
        presence_voice: 0.24,
        bright_harmonics: 0.14,
    },
    sfx: SfxEnvelopeParams {
        sword_attack_sec: 0.012,
        sword_decay_sec: 0.165,
        parry_ping_hz: 1480.0,
        parry_decay_sec: 0.420,
        spell_swell_sec: 0.180,
    },
    hero_voice: VoiceRegisterProfile {
        base_f0_hz: 238.0,
        pitch_spread_hz: 44.0,
        syllable_rate_hz: 7.6,
        formant_brightness: 0.78,
    },
    npc_voice: VoiceRegisterProfile {
        base_f0_hz: 168.0,
        pitch_spread_hz: 28.0,
        syllable_rate_hz: 5.4,
        formant_brightness: 0.48,
    },
    enemy_voice: VoiceRegisterProfile {
        base_f0_hz: 116.0,
        pitch_spread_hz: 22.0,
        syllable_rate_hz: 4.6,
        formant_brightness: 0.26,
    },
};

#[repr(u8)]
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq, Hash, Serialize, Deserialize)]
pub enum VoiceRegister {
    #[default]
    Hero = 0,
    Npc = 1,
    Enemy = 2,
}

impl VoiceRegister {
    pub const ALL: [VoiceRegister; 3] = [
        VoiceRegister::Hero,
        VoiceRegister::Npc,
        VoiceRegister::Enemy,
    ];

    pub const fn profile(self) -> &'static VoiceRegisterProfile {
        match self {
            VoiceRegister::Hero => &AUDIO_PROFILE.hero_voice,
            VoiceRegister::Npc => &AUDIO_PROFILE.npc_voice,
            VoiceRegister::Enemy => &AUDIO_PROFILE.enemy_voice,
        }
    }
}
