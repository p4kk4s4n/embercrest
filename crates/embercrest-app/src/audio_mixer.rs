use embercrest_audio::engine::{AudioBackend, AudioBusKind};
use embercrest_audio::synth::PcmBuffer;
use embercrest_core::config::AUDIO_SAMPLE_RATE;

#[derive(Clone, Debug)]
struct ActiveVoice {
    bus: AudioBusKind,
    samples: Vec<f32>,
    cursor: usize,
    looping: bool,
}

/// Pure-Rust 4-bus software mixer implementing `AudioBackend` (desktop & WebAssembly ready).
#[derive(Clone, Debug)]
pub struct SoftwareMixer {
    sample_rate: u32,
    bus_volumes: [f32; 4],
    master_muted: bool,
    unlocked: bool,
    voices: Vec<ActiveVoice>,
}

impl Default for SoftwareMixer {
    fn default() -> Self {
        Self::new(AUDIO_SAMPLE_RATE)
    }
}

impl SoftwareMixer {
    pub fn new(sample_rate: u32) -> Self {
        Self {
            sample_rate: sample_rate.max(8_000),
            bus_volumes: [0.65, 0.72, 0.88, 0.90],
            master_muted: false,
            unlocked: false,
            voices: Vec::new(),
        }
    }

    pub fn sample_rate(&self) -> u32 {
        self.sample_rate
    }

    pub fn bus_volumes(&self) -> [f32; 4] {
        self.bus_volumes
    }

    pub fn is_muted(&self) -> bool {
        self.master_muted
    }

    pub fn is_unlocked(&self) -> bool {
        self.unlocked
    }

    pub fn active_voice_count(&self) -> usize {
        self.voices.len()
    }

    /// Mixes active looping & one-shot voices into `out`, clamping smoothly to `[-0.98, 0.98]`.
    pub fn mix_mono(&mut self, out: &mut [f32]) {
        out.fill(0.0);
        if self.master_muted || self.voices.is_empty() {
            return;
        }
        let mut keep = Vec::with_capacity(self.voices.len());
        for mut v in self.voices.drain(..) {
            if v.samples.is_empty() {
                continue;
            }
            let gain = self.bus_volumes[v.bus as usize];
            let mut finished = false;
            for dst in out.iter_mut() {
                if v.cursor >= v.samples.len() {
                    if v.looping {
                        v.cursor = 0;
                    } else {
                        finished = true;
                        break;
                    }
                }
                *dst += v.samples[v.cursor] * gain;
                v.cursor += 1;
            }
            if !finished {
                keep.push(v);
            }
        }
        for s in out.iter_mut() {
            *s = s.clamp(-0.98, 0.98);
        }
        self.voices = keep;
    }
}

impl AudioBackend for SoftwareMixer {
    fn play_buffer(&mut self, bus: AudioBusKind, buffer: &PcmBuffer, looping: bool) {
        if buffer.samples.is_empty() {
            return;
        }
        if matches!(bus, AudioBusKind::Music | AudioBusKind::Ambience) {
            self.voices.retain(|v| v.bus != bus);
        } else if self.voices.len() >= 24 {
            if let Some(pos) = self
                .voices
                .iter()
                .position(|v| matches!(v.bus, AudioBusKind::Sfx | AudioBusKind::Voice))
            {
                self.voices.remove(pos);
            }
        }
        self.voices.push(ActiveVoice {
            bus,
            samples: buffer.samples.clone(),
            cursor: 0,
            looping,
        });
    }

    fn set_bus_volume(&mut self, bus: AudioBusKind, volume: f32) {
        self.bus_volumes[bus as usize] = volume.clamp(0.0, 1.0);
    }

    fn set_master_mute(&mut self, muted: bool) {
        self.master_muted = muted;
    }

    fn unlock_on_gesture(&mut self) {
        self.unlocked = true;
    }
}
