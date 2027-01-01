use std::sync::{Arc, Mutex};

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
    resample_buf: Vec<f32>,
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
            resample_buf: Vec::new(),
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

    /// Mixes and linear-resamples mono audio into an interleaved output buffer at `device_rate`.
    pub fn mix_into_interleaved(&mut self, out: &mut [f32], channels: usize, device_rate: u32) {
        let ch = channels.max(1);
        let out_frames = out.len() / ch;
        if out_frames == 0 {
            return;
        }
        let dev_sr = device_rate.max(8_000);
        if dev_sr == self.sample_rate {
            self.resample_buf.resize(out_frames, 0.0);
            let mut tmp = std::mem::take(&mut self.resample_buf);
            self.mix_mono(&mut tmp);
            for (i, &s) in tmp.iter().enumerate() {
                for c in 0..ch {
                    out[i * ch + c] = s;
                }
            }
            self.resample_buf = tmp;
            return;
        }

        let ratio = self.sample_rate as f64 / dev_sr as f64;
        let src_frames = ((out_frames as f64 * ratio).ceil() as usize).max(2);
        self.resample_buf.resize(src_frames, 0.0);
        let mut tmp = std::mem::take(&mut self.resample_buf);
        self.mix_mono(&mut tmp);

        for i in 0..out_frames {
            let pos = i as f64 * ratio;
            let idx = (pos.floor() as usize).min(src_frames - 1);
            let next = (idx + 1).min(src_frames - 1);
            let frac = (pos - idx as f64) as f32;
            let s = tmp[idx] + (tmp[next] - tmp[idx]) * frac;
            for c in 0..ch {
                out[i * ch + c] = s;
            }
        }
        self.resample_buf = tmp;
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

/// Thread-safe shared handle to `SoftwareMixer` for live `cpal` / WebAudio output streams.
#[derive(Clone, Debug, Default)]
pub struct SharedMixer(pub Arc<Mutex<SoftwareMixer>>);

impl SharedMixer {
    pub fn new(sample_rate: u32) -> Self {
        Self(Arc::new(Mutex::new(SoftwareMixer::new(sample_rate))))
    }

    pub fn bus_volumes(&self) -> [f32; 4] {
        self.0
            .lock()
            .map(|m| m.bus_volumes())
            .unwrap_or([0.65, 0.72, 0.88, 0.90])
    }

    pub fn is_muted(&self) -> bool {
        self.0.lock().map(|m| m.is_muted()).unwrap_or(false)
    }

    pub fn is_unlocked(&self) -> bool {
        self.0.lock().map(|m| m.is_unlocked()).unwrap_or(false)
    }

    pub fn active_voice_count(&self) -> usize {
        self.0.lock().map(|m| m.active_voice_count()).unwrap_or(0)
    }

    pub fn mix_into_interleaved(&self, out: &mut [f32], channels: usize, device_rate: u32) {
        if let Ok(mut m) = self.0.lock() {
            m.mix_into_interleaved(out, channels, device_rate);
        } else {
            out.fill(0.0);
        }
    }
}

impl AudioBackend for SharedMixer {
    fn play_buffer(&mut self, bus: AudioBusKind, buffer: &PcmBuffer, looping: bool) {
        if let Ok(mut m) = self.0.lock() {
            m.play_buffer(bus, buffer, looping);
        }
    }

    fn set_bus_volume(&mut self, bus: AudioBusKind, volume: f32) {
        if let Ok(mut m) = self.0.lock() {
            m.set_bus_volume(bus, volume);
        }
    }

    fn set_master_mute(&mut self, muted: bool) {
        if let Ok(mut m) = self.0.lock() {
            m.set_master_mute(muted);
        }
    }

    fn unlock_on_gesture(&mut self) {
        if let Ok(mut m) = self.0.lock() {
            m.unlock_on_gesture();
        }
    }
}
