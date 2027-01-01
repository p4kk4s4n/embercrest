use std::collections::HashMap;

use embercrest_core::config::AUDIO_SAMPLE_RATE;
use embercrest_core::types::WeaponId;
use serde::{Deserialize, Serialize};

use crate::cuesheet::{WeaponCueSheet, WeaponTakeKind};
#[cfg(not(target_arch = "wasm32"))]
use crate::manifest::{
    AmbienceId, MusicTrackId, SfxId, VoiceCueId, WEAPON_ATLAS_CSV_PATH, WEAPON_ATLAS_OGG_PATH,
};
#[cfg(target_arch = "wasm32")]
use crate::manifest::{AmbienceId, MusicTrackId, SfxId, VoiceCueId};
use crate::profile::VoiceRegister;
use crate::synth::{
    generate_ambience_loop, generate_music_loop, generate_sfx, generate_voice_blip, PcmBuffer,
};

#[repr(u8)]
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq, Hash, Serialize, Deserialize)]
pub enum AudioBusKind {
    #[default]
    Music = 0,
    Ambience = 1,
    Sfx = 2,
    Voice = 3,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct BusSettings {
    pub volume: f32,
    pub muted: bool,
}

impl Default for BusSettings {
    fn default() -> Self {
        Self {
            volume: 0.85,
            muted: false,
        }
    }
}

#[derive(Clone, Copy, Debug, PartialEq, Eq, Hash)]
pub enum AssetSourceKind {
    OggFile,
    WeaponAtlasSlice,
    ProceduralPlaceholder,
}

/// Extensible playback trait decoupling audio synthesis/assets from platform output backends.
pub trait AudioBackend {
    fn play_buffer(&mut self, bus: AudioBusKind, buffer: &PcmBuffer, looping: bool);
    fn set_bus_volume(&mut self, bus: AudioBusKind, volume: f32);
    fn set_master_mute(&mut self, muted: bool);
    fn unlock_on_gesture(&mut self);
}

#[derive(Clone, Debug, Default)]
pub struct NullAudioBackend {
    pub played: Vec<(AudioBusKind, usize, bool)>,
    pub master_muted: bool,
    pub unlocked: bool,
}

impl AudioBackend for NullAudioBackend {
    fn play_buffer(&mut self, bus: AudioBusKind, buffer: &PcmBuffer, looping: bool) {
        self.played.push((bus, buffer.samples.len(), looping));
    }

    fn set_bus_volume(&mut self, _bus: AudioBusKind, _volume: f32) {}

    fn set_master_mute(&mut self, muted: bool) {
        self.master_muted = muted;
    }

    fn unlock_on_gesture(&mut self) {
        self.unlocked = true;
    }
}

/// 4-bus audio manager supporting real `.ogg` assets, CSV-sliced weapon takes,
/// and seamless procedural PCM placeholders for assets still being drafted.
pub struct AudioManager {
    buses: [BusSettings; 4],
    master_muted: bool,
    active_music: MusicTrackId,
    active_ambience: AmbienceId,
    music: HashMap<MusicTrackId, (PcmBuffer, AssetSourceKind)>,
    ambience: HashMap<AmbienceId, (PcmBuffer, AssetSourceKind)>,
    sfx: HashMap<SfxId, (PcmBuffer, AssetSourceKind)>,
    voice: HashMap<VoiceCueId, (PcmBuffer, AssetSourceKind)>,
    weapon_takes: HashMap<(WeaponId, WeaponTakeKind), (PcmBuffer, AssetSourceKind)>,
    cuesheet: Option<WeaponCueSheet>,
}

impl Default for AudioManager {
    fn default() -> Self {
        Self::new()
    }
}

impl AudioManager {
    pub fn new() -> Self {
        Self {
            buses: [BusSettings::default(); 4],
            master_muted: false,
            active_music: MusicTrackId::Exploration,
            active_ambience: AmbienceId::ForestWind,
            music: HashMap::new(),
            ambience: HashMap::new(),
            sfx: HashMap::new(),
            voice: HashMap::new(),
            weapon_takes: HashMap::new(),
            cuesheet: None,
        }
    }

    pub fn load_procedural_only(&mut self) {
        for id in MusicTrackId::ALL {
            self.music.insert(
                id,
                (
                    generate_music_loop(id, AUDIO_SAMPLE_RATE),
                    AssetSourceKind::ProceduralPlaceholder,
                ),
            );
        }
        for id in AmbienceId::ALL {
            self.ambience.insert(
                id,
                (
                    generate_ambience_loop(id, AUDIO_SAMPLE_RATE),
                    AssetSourceKind::ProceduralPlaceholder,
                ),
            );
        }
        for id in SfxId::ALL {
            self.sfx.insert(
                id,
                (
                    generate_sfx(id, AUDIO_SAMPLE_RATE),
                    AssetSourceKind::ProceduralPlaceholder,
                ),
            );
        }
        for id in VoiceCueId::ALL {
            let reg = voice_register_for_cue(id);
            self.voice.insert(
                id,
                (
                    generate_voice_blip(reg, id as u32 + 1, AUDIO_SAMPLE_RATE),
                    AssetSourceKind::ProceduralPlaceholder,
                ),
            );
        }
        for w in WeaponId::ALL {
            for k in [
                WeaponTakeKind::Primary,
                WeaponTakeKind::Secondary,
                WeaponTakeKind::Finisher,
                WeaponTakeKind::ParryBlock,
            ] {
                let sfx_id = if k == WeaponTakeKind::ParryBlock {
                    SfxId::ParryPing
                } else {
                    SfxId::SwordSlash01
                };
                self.weapon_takes.insert(
                    (w, k),
                    (
                        generate_sfx(sfx_id, AUDIO_SAMPLE_RATE),
                        AssetSourceKind::ProceduralPlaceholder,
                    ),
                );
            }
        }
    }

    #[cfg(not(target_arch = "wasm32"))]
    pub fn load_from_asset_root(&mut self, root: &str) {
        self.load_procedural_only();

        let try_ogg = |rel: &str| -> Option<PcmBuffer> {
            let full = format!("{root}/{rel}");
            let bytes = std::fs::read(full).ok()?;
            crate::synth::decode_ogg_mono(&bytes).ok()
        };

        for id in MusicTrackId::ALL {
            if let Some(buf) = try_ogg(id.rel_path()) {
                self.music.insert(id, (buf, AssetSourceKind::OggFile));
            }
        }
        for id in AmbienceId::ALL {
            if let Some(buf) = try_ogg(id.rel_path()) {
                self.ambience.insert(id, (buf, AssetSourceKind::OggFile));
            }
        }
        for id in SfxId::ALL {
            if let Some(buf) = try_ogg(id.rel_path()) {
                self.sfx.insert(id, (buf, AssetSourceKind::OggFile));
            }
        }
        for id in VoiceCueId::ALL {
            if let Some(buf) = try_ogg(id.rel_path()) {
                self.voice.insert(id, (buf, AssetSourceKind::OggFile));
            }
        }

        let csv_path = format!("{root}/{WEAPON_ATLAS_CSV_PATH}");
        if let (Ok(csv_text), Some(atlas_bytes)) = (
            std::fs::read_to_string(csv_path),
            std::fs::read(format!("{root}/{WEAPON_ATLAS_OGG_PATH}")).ok(),
        ) {
            let _ = self.load_weapon_atlas_bytes(&atlas_bytes, &csv_text);
        }
    }

    pub fn load_music_ogg_bytes(&mut self, id: MusicTrackId, bytes: &[u8]) -> Result<(), String> {
        let buf = crate::synth::decode_ogg_mono(bytes)?;
        self.music.insert(id, (buf, AssetSourceKind::OggFile));
        Ok(())
    }

    pub fn load_ambience_ogg_bytes(&mut self, id: AmbienceId, bytes: &[u8]) -> Result<(), String> {
        let buf = crate::synth::decode_ogg_mono(bytes)?;
        self.ambience.insert(id, (buf, AssetSourceKind::OggFile));
        Ok(())
    }

    pub fn load_sfx_ogg_bytes(&mut self, id: SfxId, bytes: &[u8]) -> Result<(), String> {
        let buf = crate::synth::decode_ogg_mono(bytes)?;
        self.sfx.insert(id, (buf, AssetSourceKind::OggFile));
        Ok(())
    }

    pub fn load_voice_ogg_bytes(&mut self, id: VoiceCueId, bytes: &[u8]) -> Result<(), String> {
        let buf = crate::synth::decode_ogg_mono(bytes)?;
        self.voice.insert(id, (buf, AssetSourceKind::OggFile));
        Ok(())
    }

    pub fn load_weapon_atlas_bytes(
        &mut self,
        ogg_bytes: &[u8],
        csv_text: &str,
    ) -> Result<usize, String> {
        let atlas = crate::synth::decode_ogg_mono(ogg_bytes)?;
        let sheet = WeaponCueSheet::parse_csv(csv_text)?;
        let mut loaded = 0usize;
        for entry in sheet.entries() {
            let slice = atlas.slice_seconds(entry.start_sec, entry.end_sec);
            if !slice.is_empty() {
                self.weapon_takes.insert(
                    (entry.weapon_id, entry.take_kind),
                    (slice, AssetSourceKind::WeaponAtlasSlice),
                );
                loaded += 1;
            }
        }
        self.cuesheet = Some(sheet);
        Ok(loaded)
    }

    pub fn set_music_track(&mut self, track: MusicTrackId, backend: &mut dyn AudioBackend) {
        self.active_music = track;
        if let Some((buf, _)) = self.music.get(&track) {
            backend.play_buffer(AudioBusKind::Music, buf, true);
        }
    }

    pub fn set_ambience(&mut self, id: AmbienceId, backend: &mut dyn AudioBackend) {
        self.active_ambience = id;
        if let Some((buf, _)) = self.ambience.get(&id) {
            backend.play_buffer(AudioBusKind::Ambience, buf, true);
        }
    }

    pub fn play_sfx(&self, id: SfxId, backend: &mut dyn AudioBackend) {
        if let Some((buf, _)) = self.sfx.get(&id) {
            backend.play_buffer(AudioBusKind::Sfx, buf, false);
        }
    }

    pub fn play_weapon_sfx(
        &self,
        weapon: WeaponId,
        take: WeaponTakeKind,
        backend: &mut dyn AudioBackend,
    ) {
        if let Some((buf, _)) = self.weapon_takes.get(&(weapon, take)) {
            backend.play_buffer(AudioBusKind::Sfx, buf, false);
        }
    }

    pub fn play_voice(&self, cue: VoiceCueId, backend: &mut dyn AudioBackend) {
        if let Some((buf, _)) = self.voice.get(&cue) {
            backend.play_buffer(AudioBusKind::Voice, buf, false);
        }
    }

    pub fn set_bus_volume(
        &mut self,
        bus: AudioBusKind,
        volume: f32,
        backend: &mut dyn AudioBackend,
    ) {
        let clamped = volume.clamp(0.0, 1.0);
        self.buses[bus as usize].volume = clamped;
        backend.set_bus_volume(bus, clamped);
    }

    pub fn toggle_mute(&mut self, backend: &mut dyn AudioBackend) -> bool {
        self.master_muted = !self.master_muted;
        backend.set_master_mute(self.master_muted);
        self.master_muted
    }

    /// Returns `(ogg_file_count, weapon_atlas_slice_count, procedural_placeholder_count)`.
    pub fn asset_source_counts(&self) -> (usize, usize, usize) {
        let mut ogg = 0usize;
        let mut atlas = 0usize;
        let mut proc_count = 0usize;
        let mut tally = |kind: AssetSourceKind| match kind {
            AssetSourceKind::OggFile => ogg += 1,
            AssetSourceKind::WeaponAtlasSlice => atlas += 1,
            AssetSourceKind::ProceduralPlaceholder => proc_count += 1,
        };
        for (_, k) in self.music.values() {
            tally(*k);
        }
        for (_, k) in self.ambience.values() {
            tally(*k);
        }
        for (_, k) in self.sfx.values() {
            tally(*k);
        }
        for (_, k) in self.voice.values() {
            tally(*k);
        }
        for (_, k) in self.weapon_takes.values() {
            tally(*k);
        }
        (ogg, atlas, proc_count)
    }

    pub fn cuesheet(&self) -> Option<&WeaponCueSheet> {
        self.cuesheet.as_ref()
    }

    pub fn active_music(&self) -> MusicTrackId {
        self.active_music
    }

    pub fn active_ambience(&self) -> AmbienceId {
        self.active_ambience
    }
}

const fn voice_register_for_cue(id: VoiceCueId) -> VoiceRegister {
    match id {
        VoiceCueId::HeroBlip01 | VoiceCueId::HeroParry01 | VoiceCueId::HeroDrake01 => {
            VoiceRegister::Hero
        }
        VoiceCueId::EnemyGrunt01 | VoiceCueId::EnemyAggro01 | VoiceCueId::MalakorPhase2 => {
            VoiceRegister::Enemy
        }
        _ => VoiceRegister::Npc,
    }
}
