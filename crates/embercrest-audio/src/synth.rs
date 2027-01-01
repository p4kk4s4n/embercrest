use std::f32::consts::TAU;
use std::io::Cursor;

use embercrest_core::math::Rng;
use lewton::inside_ogg::OggStreamReader;

use crate::manifest::{AmbienceId, MusicTrackId, SfxId};
use crate::profile::{VoiceRegister, AUDIO_PROFILE};

/// Mono float PCM buffer used by both decoded `.ogg` assets and procedural fallbacks.
#[derive(Clone, Debug, PartialEq)]
pub struct PcmBuffer {
    pub sample_rate: u32,
    pub samples: Vec<f32>,
}

impl PcmBuffer {
    pub fn is_empty(&self) -> bool {
        self.samples.is_empty()
    }

    pub fn rms(&self) -> f32 {
        if self.samples.is_empty() {
            return 0.0;
        }
        let sum_sq: f32 = self.samples.iter().map(|s| s * s).sum();
        (sum_sq / self.samples.len() as f32).sqrt()
    }

    pub fn peak(&self) -> f32 {
        self.samples
            .iter()
            .map(|s| s.abs())
            .fold(0.0_f32, f32::max)
    }

    pub fn is_finite(&self) -> bool {
        self.samples.iter().all(|s| s.is_finite())
    }

    pub fn loop_discontinuity(&self) -> f32 {
        if self.samples.len() < 2 {
            return 0.0;
        }
        let first = self.samples[0];
        let last = self.samples[self.samples.len() - 1];
        (last - first).abs()
    }

    pub fn slice_seconds(&self, start_sec: f32, end_sec: f32) -> PcmBuffer {
        let sr = self.sample_rate as f32;
        let s_idx = ((start_sec.max(0.0) * sr) as usize).min(self.samples.len());
        let e_idx = ((end_sec.max(start_sec) * sr) as usize).min(self.samples.len());
        PcmBuffer {
            sample_rate: self.sample_rate,
            samples: self.samples[s_idx..e_idx].to_vec(),
        }
    }
}

/// Decodes an Ogg Vorbis byte slice into a mono `f32` PCM buffer.
pub fn decode_ogg_mono(bytes: &[u8]) -> Result<PcmBuffer, String> {
    let mut reader = OggStreamReader::new(Cursor::new(bytes))
        .map_err(|e| format!("OGG header decode error: {e}"))?;
    let sample_rate = reader.ident_hdr.audio_sample_rate;
    let channels = (reader.ident_hdr.audio_channels as usize).max(1);
    let mut mono = Vec::new();

    while let Some(packet) = reader
        .read_dec_packet_itl()
        .map_err(|e| format!("OGG packet decode error: {e}"))?
    {
        for frame in packet.chunks(channels) {
            let sum: f32 = frame.iter().map(|&s| s as f32 / 32_768.0).sum();
            mono.push((sum / frame.len().max(1) as f32).clamp(-1.0, 1.0));
        }
    }

    Ok(PcmBuffer {
        sample_rate,
        samples: mono,
    })
}

/// True overlap-add loop crossfade so looping buffers have zero dip or click at seam boundaries.
fn apply_loop_crossfade(samples: &mut Vec<f32>, fade_len: usize) {
    let n = samples.len();
    let fl = fade_len.min(n / 4);
    if fl < 2 {
        return;
    }
    let body_len = n - fl;
    for i in 0..fl {
        let t = i as f32 / fl as f32;
        let angle = t * std::f32::consts::FRAC_PI_2;
        let fade_in = angle.sin();
        let fade_out = angle.cos();
        samples[i] = samples[i] * fade_in + samples[body_len + i] * fade_out;
    }
    samples.truncate(body_len);
}

fn normalize_peak(samples: &mut [f32], target_peak: f32) {
    let peak = samples.iter().map(|s| s.abs()).fold(0.0_f32, f32::max);
    if peak > 1e-5 {
        let gain = (target_peak / peak).min(4.0);
        for s in samples.iter_mut() {
            *s = (*s * gain).clamp(-0.98, 0.98);
        }
    }
}

pub fn generate_music_loop(track: MusicTrackId, sample_rate: u32) -> PcmBuffer {
    let duration_sec = AUDIO_PROFILE.tempo.bar_duration_sec * 2.0;
    let count = (sample_rate as f32 * duration_sec) as usize;
    let mut samples = Vec::with_capacity(count);
    let (base_hz, drive, target_rms) = match track {
        MusicTrackId::Exploration => (220.0_f32, 0.25_f32, 0.30_f32),
        MusicTrackId::Combat => (164.8_f32, 0.85_f32, 0.56_f32),
        MusicTrackId::Boss => (110.0_f32, 1.0_f32, 0.64_f32),
    };

    for i in 0..count {
        let t = i as f32 / sample_rate as f32;
        let beat = (t / AUDIO_PROFILE.tempo.beat_interval_sec) % 4.0;
        let pad = (t * base_hz * TAU).sin() * 0.4 + (t * base_hz * 1.5 * TAU).sin() * 0.25;
        let pulse = ((beat * TAU).sin() * 0.5 + 0.5) * drive;
        let lead = (t * base_hz * 2.0 * TAU).sin() * pulse * 0.35;
        let mut s = (pad + lead) * target_rms;
        if track == MusicTrackId::Boss {
            s += (t * base_hz * 0.5 * TAU).sin() * 0.22;
        }
        samples.push(s);
    }
    apply_loop_crossfade(&mut samples, (sample_rate / 16) as usize);
    PcmBuffer {
        sample_rate,
        samples,
    }
}

pub fn generate_ambience_loop(id: AmbienceId, sample_rate: u32) -> PcmBuffer {
    let fade_len = (sample_rate / 8) as usize;
    let count = (sample_rate as f32 * 2.0) as usize + fade_len;
    let mut samples = Vec::with_capacity(count);
    let mut rng = Rng::new(0x00A1_B1E0_0000 + id as u64);
    let mut lp = 0.0_f32;

    for i in 0..count {
        let t = i as f32 / sample_rate as f32;
        let noise = rng.range(-1.0, 1.0);
        lp += (noise - lp) * 0.05;
        let s = match id {
            AmbienceId::ForestWind => lp * 0.32 * (0.7 + 0.3 * (t * 0.5 * TAU).sin()),
            AmbienceId::VillageForge => {
                let clank = if (t % 1.0) < 0.14 {
                    ((t % 1.0) * -26.0).exp() * (t * 1180.0 * TAU).sin() * 0.45
                } else {
                    0.0
                };
                lp * 0.16 + clank
            }
            AmbienceId::MagicShimmer => {
                (t * 523.25 * TAU).sin() * 0.12 + (t * 783.99 * TAU).sin() * 0.08
            }
            AmbienceId::StrongholdLava => lp * 0.42 + (t * 55.0 * TAU).sin() * 0.14,
        };
        samples.push(s);
    }
    apply_loop_crossfade(&mut samples, fade_len);
    PcmBuffer {
        sample_rate,
        samples,
    }
}

pub fn generate_sfx(id: SfxId, sample_rate: u32) -> PcmBuffer {
    let dur = match id {
        SfxId::ParryPing | SfxId::HealChime => AUDIO_PROFILE.sfx.parry_decay_sec,
        SfxId::QuestComplete | SfxId::LevelUp => 0.72,
        SfxId::DrakefireRoar => 0.85,
        _ => AUDIO_PROFILE.sfx.sword_decay_sec.max(0.24),
    };
    let count = (sample_rate as f32 * dur) as usize;
    let mut samples = Vec::with_capacity(count);
    let mut rng = Rng::new(0x005F_8000_0000 + id as u64);

    for i in 0..count {
        let t = i as f32 / sample_rate as f32;
        let u = i as f32 / count.max(1) as f32;
        let env = (1.0 - u).powf(2.0);
        let s = match id {
            SfxId::SwordSlash01 | SfxId::SwordSlash02 => {
                let freq = if id == SfxId::SwordSlash01 {
                    520.0
                } else {
                    640.0
                };
                rng.range(-1.0, 1.0) * 0.55 * env + (t * freq * TAU).sin() * 0.25 * env
            }
            SfxId::ParryPing => {
                let f = AUDIO_PROFILE.sfx.parry_ping_hz;
                ((t * f * TAU).sin() + (t * f * 1.98 * TAU).sin() * 0.5) * env * 0.65
            }
            SfxId::BlockThud | SfxId::HorseHoof01 | SfxId::HorseHoof02 => {
                let f = if id == SfxId::HorseHoof02 { 155.0 } else { 125.0 };
                (t * f * TAU).sin() * env * 0.75 + rng.range(-0.2, 0.2) * env
            }
            SfxId::BowTwang => (t * 280.0 * TAU).sin() * env * 0.65,
            SfxId::SpellCast => (t * (320.0 + u * 480.0) * TAU).sin() * env * 0.55,
            SfxId::HealChime | SfxId::QuestComplete | SfxId::LevelUp => {
                let step = (u * 3.0) as usize;
                let notes = [523.25_f32, 659.25, 783.99, 1046.5];
                (t * notes[step.min(3)] * TAU).sin() * (1.0 - u * 0.6) * 0.55
            }
            SfxId::DragonWingbeat => rng.range(-1.0, 1.0) * 0.5 * (u * std::f32::consts::PI).sin(),
            SfxId::DrakefireRoar => {
                rng.range(-1.0, 1.0) * 0.55 * env + (t * 92.0 * TAU).sin() * 0.45 * env
            }
        };
        samples.push(s);
    }
    normalize_peak(&mut samples, 0.88);
    PcmBuffer {
        sample_rate,
        samples,
    }
}

pub fn generate_voice_blip(reg: VoiceRegister, seed: u32, sample_rate: u32) -> PcmBuffer {
    let prof = reg.profile();
    let count = (sample_rate as f32 * 0.14) as usize;
    let mut samples = Vec::with_capacity(count);
    let mut rng = Rng::new(seed as u64 + 0x0000_0000_B11B);
    let pitch = prof.base_f0_hz + rng.range(-prof.pitch_spread_hz, prof.pitch_spread_hz) * 0.4;

    for i in 0..count {
        let t = i as f32 / sample_rate as f32;
        let u = i as f32 / count.max(1) as f32;
        let env = (u * std::f32::consts::PI).sin();
        let f = pitch * (1.0 + 0.08 * (u * 6.0).sin());
        let harm = (t * f * TAU).sin() + prof.formant_brightness * 0.45 * (t * f * 2.0 * TAU).sin();
        samples.push(harm * env * 0.5);
    }
    normalize_peak(&mut samples, 0.82);
    PcmBuffer {
        sample_rate,
        samples,
    }
}
