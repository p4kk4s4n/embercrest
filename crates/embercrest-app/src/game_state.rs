use embercrest_audio::cuesheet::WeaponTakeKind;
use embercrest_audio::engine::{AudioBackend, AudioBusKind, AudioManager};
use embercrest_audio::manifest::{AmbienceId, MusicTrackId, SfxId, VoiceCueId};
use embercrest_combat::combat::{
    CombatAnimEvent, CombatHeroSlot, CombatInput, CombatSystem, EnemyState,
};
use embercrest_combat::weapons::get_weapon_def;
use embercrest_coop::party::{PartyMemberSlot, PartySession, PartySlotMode};
use embercrest_core::config::{
    default_graphics_tier, GraphicsTier, APP_VERSION, OAKHAVEN_WORLD_X, OAKHAVEN_WORLD_Z,
    WORLD_SEED,
};
use embercrest_core::input::{ActionBits, PlayerInputFrame};
use embercrest_core::math::{dist_2d, ColorRgba};
use embercrest_core::rig_contract::HeroClassId;
use embercrest_core::types::{ColliderAabb, NpcArchetype, WeaponId};
use embercrest_core::updater::AutoUpdater;
use embercrest_entities::chibi_rig::{ChibiAnimState, ChibiRigState};
use embercrest_entities::enemy_ai::{step_enemy_ai, EnemyAiEvent, EnemyAiStepInput};
use embercrest_entities::mounts::{ActiveMount, MountStepInput, MountSystem};
use embercrest_entities::player_class::get_hero_class_def;
use embercrest_render::camera::CameraRig;
use embercrest_render::portraits::PortraitBank;
use embercrest_story::dialogue::{
    ActiveBark, EnemyBarkTrigger, HeroBarkTrigger, ProceduralDialogueEngine, VoiceRegisterKind,
};
use embercrest_story::save::{deserialize_snapshot, serialize_snapshot, SaveSnapshot};
use embercrest_story::story::{StorySaveData, VengeanceStoryManager};
use embercrest_world::camps::CampBuilder;
use embercrest_world::npcs::NpcManager;
use embercrest_world::settlements::SettlementBuilder;
use embercrest_world::world_gen::WorldGen;
use glam::Vec3;

use crate::audio_mixer::SoftwareMixer;
use crate::touch::TouchController;

#[repr(u8)]
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq, Hash)]
pub enum AppScreen {
    #[default]
    CampfireSelect = 0,
    Exploring = 1,
}

#[derive(Clone, Debug)]
pub struct HudToggles {
    pub show_map: bool,
    pub show_journal: bool,
    pub show_skills: bool,
    pub show_settings: bool,
    pub show_diagnostics: bool,
    pub fxaa_enabled: bool,
    pub bloom_enabled: bool,
    pub outlines_enabled: bool,
    pub show_subtitles: bool,
    pub lock_on_enabled: bool,
    pub active_npc_id: Option<i32>,
}

impl Default for HudToggles {
    fn default() -> Self {
        Self {
            show_map: false,
            show_journal: false,
            show_skills: false,
            show_settings: false,
            show_diagnostics: false,
            fxaa_enabled: true,
            bloom_enabled: true,
            outlines_enabled: true,
            show_subtitles: true,
            lock_on_enabled: false,
            active_npc_id: None,
        }
    }
}

/// Complete cross-platform simulation state shared by desktop `winit` and future `wasm32` hosts.
pub struct GameState {
    pub screen: AppScreen,
    pub selected_class: HeroClassId,
    pub graphics_tier: GraphicsTier,
    pub hud: HudToggles,
    pub world: WorldGen,
    pub settlements: SettlementBuilder,
    pub camps: CampBuilder,
    pub npcs: NpcManager,
    pub story: VengeanceStoryManager,
    pub dialogue: ProceduralDialogueEngine,
    pub combat: CombatSystem,
    pub mounts: MountSystem,
    pub party: PartySession,
    pub camera: CameraRig,
    pub touch: TouchController,
    pub audio: AudioManager,
    pub mixer: SoftwareMixer,
    pub updater: AutoUpdater,
    pub hero_rigs: [ChibiRigState; 4],
    pub portraits: Option<PortraitBank>,
    pub tick: u32,
    pub elapsed_sec: f32,
    pub toast_text: String,
    pub toast_timer: f32,
    pub fps_estimate: f32,
    nearby_colliders: Vec<ColliderAabb>,
}

impl GameState {
    pub fn new_headless() -> Self {
        let mut world = WorldGen::new(WORLD_SEED);
        let mut settlements = SettlementBuilder::new();
        settlements.build_layout(&mut world);

        let mut camps = CampBuilder::new();
        camps.build_layout(&mut world, &settlements);

        let mut npcs = NpcManager::new();
        npcs.build_layout(&world, &settlements);

        let story = VengeanceStoryManager::new();
        story.sync_npc_beacons(&mut npcs);

        let mut mounts = MountSystem::new();
        let stockade_pos = camps.stronghold_arena_pos() + Vec3::new(-28.0, 0.0, 26.0);
        mounts.init(stockade_pos);

        let spawn_y = world.sample_height(OAKHAVEN_WORLD_X, OAKHAVEN_WORLD_Z + 6.0);
        let spawn = Vec3::new(OAKHAVEN_WORLD_X, spawn_y, OAKHAVEN_WORLD_Z + 6.0);

        let mut party = PartySession::new();
        party.init_solo(HeroClassId::VanguardKnight, spawn, 0.0);

        let mut combat = CombatSystem::new();
        let combat_slots = Self::copy_to_combat_slots(party.slots());
        combat.init_for_party(&combat_slots);
        combat.populate_from_camps(camps.camps());

        let mut camera = CameraRig::new();
        camera.snap_to(spawn);

        let mut audio = AudioManager::new();
        audio.load_procedural_only();

        let mut mixer = SoftwareMixer::default();
        audio.set_music_track(MusicTrackId::Exploration, &mut mixer);
        audio.set_ambience(AmbienceId::ForestWind, &mut mixer);

        let portraits = PortraitBank::load_embedded().ok();

        Self {
            screen: AppScreen::CampfireSelect,
            selected_class: HeroClassId::VanguardKnight,
            graphics_tier: default_graphics_tier(),
            hud: HudToggles::default(),
            world,
            settlements,
            camps,
            npcs,
            story,
            dialogue: ProceduralDialogueEngine::new(WORLD_SEED ^ 0x0D1A_106E),
            combat,
            mounts,
            party,
            camera,
            touch: TouchController::new(),
            audio,
            mixer,
            updater: AutoUpdater::new(APP_VERSION),
            hero_rigs: std::array::from_fn(|_| ChibiRigState::new()),
            portraits,
            tick: 0,
            elapsed_sec: 0.0,
            toast_text: String::new(),
            toast_timer: 0.0,
            fps_estimate: 60.0,
            nearby_colliders: Vec::new(),
        }
    }

    #[cfg(not(target_arch = "wasm32"))]
    pub fn load_real_audio_assets(&mut self, asset_root: &str) {
        self.audio.load_from_asset_root(asset_root);
        self.audio
            .set_music_track(self.audio.active_music(), &mut self.mixer);
        self.audio
            .set_ambience(self.audio.active_ambience(), &mut self.mixer);
    }

    pub fn push_toast(&mut self, msg: impl Into<String>, secs: f32) {
        self.toast_text = msg.into();
        self.toast_timer = secs.max(0.5);
    }

    pub fn select_class_and_begin(&mut self, class_id: HeroClassId) {
        self.selected_class = class_id;
        let spawn_y = self
            .world
            .sample_height(OAKHAVEN_WORLD_X, OAKHAVEN_WORLD_Z + 6.0);
        let spawn = Vec3::new(OAKHAVEN_WORLD_X, spawn_y, OAKHAVEN_WORLD_Z + 6.0);
        self.party.init_solo(class_id, spawn, 0.0);
        let slots = Self::copy_to_combat_slots(self.party.slots());
        self.combat.init_for_party(&slots);
        self.combat.sync_class_weapon(0, class_id);
        self.camera.snap_to(spawn);
        self.screen = AppScreen::Exploring;
        self.mixer.unlock_on_gesture();
        let def = get_hero_class_def(class_id);
        self.push_toast(format!("Journey begun as {}!", def.name), 3.6);
        let line = self
            .dialogue
            .generate_hero_bark(HeroBarkTrigger::AshfangFire, def.skill_names[0]);
        self.dialogue.push_world_bark(ActiveBark {
            speaker: def.name.to_string(),
            text: line,
            world_pos: spawn + Vec3::Y * 2.2,
            reg: VoiceRegisterKind::Hero,
            age: 0.0,
            duration: 4.5,
            is_hero: true,
        });
        self.audio.play_voice(VoiceCueId::HeroBlip01, &mut self.mixer);
    }

    pub fn toggle_ai_party(&mut self) -> bool {
        let on = self.party.toggle_ai_companions();
        let cslots = Self::copy_to_combat_slots(self.party.slots());
        for i in 1..4 {
            if cslots[i].active {
                self.combat.sync_class_weapon(i, cslots[i].class_id);
            }
        }
        self.push_toast(
            if on {
                "AI D&D Party Companions Joined!"
            } else {
                "AI Party Companions Dismissed."
            },
            2.8,
        );
        on
    }

    pub fn toggle_training_raiders(&mut self) -> bool {
        if self.combat.raiders_active() {
            self.combat.clear_raiders();
            self.push_toast("Training Raiders cleared.", 2.2);
            false
        } else {
            let p = self.party.slots()[0].pos;
            let anchor = p + Vec3::new(0.0, 0.0, -9.0);
            self.combat
                .spawn_training_raiders(anchor, |x, z| self.world.sample_height(x, z));
            self.audio
                .set_music_track(MusicTrackId::Combat, &mut self.mixer);
            self.audio.play_voice(VoiceCueId::EnemyAggro01, &mut self.mixer);
            self.push_toast("Ashfang Training Raiders spawned!", 2.8);
            true
        }
    }

    pub fn toggle_horse_mount(&mut self) -> bool {
        if !self.mounts.horse_unlocked() {
            self.push_toast("Horse locked (discover a Market Village!).", 2.5);
            return false;
        }
        let leader = self.party.slots()[0];
        let mounted = self.mounts.toggle_horse(leader.pos, leader.yaw);
        if mounted {
            self.audio.play_sfx(SfxId::HorseHoof01, &mut self.mixer);
            let line = self
                .dialogue
                .generate_hero_bark(HeroBarkTrigger::HorseMountRelief, "");
            self.dialogue.push_world_bark(ActiveBark {
                speaker: "Hero".to_string(),
                text: line,
                world_pos: leader.pos + Vec3::Y * 2.2,
                reg: VoiceRegisterKind::Hero,
                age: 0.0,
                duration: 4.0,
                is_hero: true,
            });
        }
        mounted
    }

    pub fn toggle_drake_mount(&mut self) -> bool {
        if !self.mounts.drake_unlocked() {
            self.push_toast("Sky-Drake locked (shatter 3 chains at Stronghold).", 2.8);
            return false;
        }
        let leader = self.party.slots()[0];
        let mounted = self.mounts.toggle_sky_drake(leader.pos, leader.yaw);
        if mounted {
            self.audio.play_sfx(SfxId::DragonWingbeat, &mut self.mixer);
            self.audio
                .play_voice(VoiceCueId::HeroDrake01, &mut self.mixer);
            let line = self
                .dialogue
                .generate_hero_bark(HeroBarkTrigger::DrakeLaunch, "");
            self.dialogue.push_world_bark(ActiveBark {
                speaker: "Hero".to_string(),
                text: line,
                world_pos: leader.pos + Vec3::Y * 2.4,
                reg: VoiceRegisterKind::Hero,
                age: 0.0,
                duration: 4.2,
                is_hero: true,
            });
        }
        mounted
    }

    pub fn drink_potion(&mut self) -> bool {
        let slot = &mut self.party.slots_mut()[0];
        let ok = self.story.drink_healing_potion(&mut slot.hp, slot.max_hp);
        if ok {
            self.audio.play_sfx(SfxId::HealChime, &mut self.mixer);
            self.push_toast(
                format!(
                    "Potion healed! ({}/{})",
                    self.story.potion_charges(),
                    self.story.max_potion_charges()
                ),
                2.0,
            );
        }
        ok
    }

    pub fn interact_nearest_npc(&mut self) -> Option<String> {
        let pos = self.party.slots()[0].pos;
        let npc_id = self.npcs.find_nearest_interactable(pos, 6.0)?.id;
        let npc = self.npcs.find_by_id(npc_id)?.clone();
        self.hud.active_npc_id = Some(npc_id);
        let voice_cue = match npc.archetype {
            NpcArchetype::VillageElder => VoiceCueId::NpcElder01,
            NpcArchetype::StoutBlacksmith => VoiceCueId::NpcBlacksmith01,
            NpcArchetype::WayfinderScout => VoiceCueId::NpcScout01,
            NpcArchetype::MeadowHerbalist => VoiceCueId::NpcHerbalist01,
            NpcArchetype::TownGuildmaster => VoiceCueId::NpcGuildmaster01,
            NpcArchetype::SkyCragDragonKeeper => VoiceCueId::NpcDragonkeeper01,
        };
        self.audio.play_voice(voice_cue, &mut self.mixer);
        let greeting = self
            .dialogue
            .generate_npc_greeting(npc.archetype, "Embercrest");
        self.dialogue.push_world_bark(ActiveBark {
            speaker: npc.name.clone(),
            text: greeting.clone(),
            world_pos: npc.pos + Vec3::Y * 2.1,
            reg: VoiceRegisterKind::Npc,
            age: 0.0,
            duration: 4.5,
            is_hero: false,
        });
        Some(greeting)
    }

    pub fn near_interactable(&self) -> bool {
        let pos = self.party.slots()[0].pos;
        self.npcs.find_nearest_interactable(pos, 6.0).is_some()
    }

    pub fn equip_weapon(&mut self, weapon_id: WeaponId) {
        self.combat.equip_weapon(0, weapon_id);
        let hs = &mut self.combat.hero_states_mut()[0];
        hs.weapon_forge_dmg_mult = self.story.weapon_forge_damage_mult(weapon_id);
        hs.weapon_forge_posture_mult = self.story.weapon_forge_posture_mult(weapon_id);
        self.push_toast(
            format!("Equipped {}", get_weapon_def(weapon_id).short_name),
            2.2,
        );
    }

    pub fn set_bus_volume(&mut self, bus: AudioBusKind, vol: f32) {
        self.audio.set_bus_volume(bus, vol, &mut self.mixer);
    }

    pub fn toggle_mute(&mut self) -> bool {
        self.audio.toggle_mute(&mut self.mixer)
    }

    pub fn step(&mut self, frame: &PlayerInputFrame, combat_in: &CombatInput, dt: f32) {
        let clamped_dt = dt.clamp(1e-4, 0.1);
        self.tick = self.tick.wrapping_add(1);
        self.elapsed_sec += clamped_dt;
        if self.toast_timer > 0.0 {
            self.toast_timer = (self.toast_timer - clamped_dt).max(0.0);
        }

        let _ = self.updater.tick(clamped_dt, self.hud.active_npc_id.is_some());
        self.dialogue.update(clamped_dt);

        if self.screen == AppScreen::CampfireSelect {
            self.hero_rigs[0].set_anim_state(ChibiAnimState::CampfireSeated);
            let p = self.party.slots()[0].pos;
            self.hero_rigs[0].evaluate_pose(p, self.elapsed_sec * 0.45, 0.0, clamped_dt);
            self.camera.update(
                p,
                None::<&fn(f32, f32) -> f32>,
                &[],
                &[],
                clamped_dt,
            );
            return;
        }

        let actions = frame.actions();
        if actions.contains(ActionBits::FLASK) {
            self.drink_potion();
        }
        if actions.contains(ActionBits::INTERACT) {
            let _ = self.interact_nearest_npc();
        }
        if actions.contains(ActionBits::HORSE) {
            let _ = self.toggle_horse_mount();
        }
        if actions.contains(ActionBits::DRAGON) {
            let _ = self.toggle_drake_mount();
        }

        let h_fn = |x: f32, z: f32| self.world.sample_height(x, z);
        if self.mounts.is_mounted() {
            let sb = self.combat.hero_states()[0].skill_tree.compute_bonuses();
            let mi = MountStepInput {
                move_x: PlayerInputFrame::dequantize_axis(frame.move_x),
                move_z: PlayerInputFrame::dequantize_axis(frame.move_z),
                aim_yaw: PlayerInputFrame::dequantize_angle_deg10(frame.aim_yaw_deg10),
                ascend_held: actions.contains(ActionBits::FLY_UP),
                descend_held: actions.contains(ActionBits::FLY_DOWN),
                drakefire_active: actions.contains(ActionBits::ATTACK)
                    && self.mounts.active_mount() == ActiveMount::SkyDrake,
                dt: clamped_dt,
            };
            let mout = self.mounts.update(&mi, &sb, &self.world);
            self.party.slots_mut()[0].pos = mout.rider_pos;
            self.party.slots_mut()[0].yaw = mout.rider_yaw;
            if mout.step_hoof {
                self.audio.play_sfx(
                    if self.tick.is_multiple_of(2) {
                        SfxId::HorseHoof01
                    } else {
                        SfxId::HorseHoof02
                    },
                    &mut self.mixer,
                );
            }
            if mout.wing_flap {
                self.audio.play_sfx(SfxId::DragonWingbeat, &mut self.mixer);
            }
        } else {
            self.party.apply_input_frame(frame, &h_fn, clamped_dt);
        }

        self.party
            .update_ai_companions(&h_fn, self.tick, clamped_dt);

        // Step combat and sync hero resource pools.
        let mut cslots = Self::copy_to_combat_slots(self.party.slots());
        let time_scale = self.combat.step_hero_inputs(&mut cslots, 0, combat_in, clamped_dt);
        let scaled_dt = clamped_dt * time_scale;

        let anim_ev = self.combat.hero_states()[0].last_anim_event;
        match anim_ev {
            CombatAnimEvent::LightSlash(_) | CombatAnimEvent::HeavySlash | CombatAnimEvent::Riposte => {
                let wid = self.combat.hero_states()[0].weapon_id;
                let take = match anim_ev {
                    CombatAnimEvent::HeavySlash | CombatAnimEvent::Riposte => WeaponTakeKind::Finisher,
                    _ => WeaponTakeKind::Primary,
                };
                self.audio.play_weapon_sfx(wid, take, &mut self.mixer);
            }
            CombatAnimEvent::Parry => {
                self.audio.play_sfx(SfxId::ParryPing, &mut self.mixer);
                self.audio
                    .play_voice(VoiceCueId::HeroParry01, &mut self.mixer);
            }
            CombatAnimEvent::Block => {
                self.audio.play_sfx(SfxId::BlockThud, &mut self.mixer);
            }
            CombatAnimEvent::CastSkill(_) => {
                self.audio.play_sfx(SfxId::SpellCast, &mut self.mixer);
            }
            _ => {}
        }

        // Update nearby enemies using AI state machine.
        let leader_pos = cslots[0].pos;
        let enemy_count = self.combat.raiders().len();
        let mut ai_hits: Vec<(usize, f32, bool)> = Vec::new();
        for idx in 0..enemy_count {
            let e_pos = self.combat.raiders()[idx].pos;
            if dist_2d(leader_pos.x, leader_pos.z, e_pos.x, e_pos.z) > 85.0 {
                continue;
            }
            let input = EnemyAiStepInput {
                target_slot: 0,
                target_pos: leader_pos,
                has_target: true,
                global_time: self.elapsed_sec,
                dt: scaled_dt,
            };
            let events = step_enemy_ai(&mut self.combat.raiders_mut()[idx], &input, &h_fn);
            for ev in events {
                if let EnemyAiEvent::MeleeHitHero {
                    slot,
                    damage,
                    unblockable,
                } = ev
                {
                    ai_hits.push((slot, damage, unblockable));
                }
            }
        }
        for (slot, damage, unblockable) in ai_hits {
            self.combat.resolve_incoming_hit_on_hero(
                &mut cslots,
                slot,
                embercrest_combat::combat::IncomingHit {
                    attacker_idx: None,
                    damage,
                    unblockable,
                    is_projectile: false,
                },
            );
        }

        Self::copy_back_party_slots(&cslots, self.party.slots_mut());

        // Discovery & stronghold gate unlock.
        if let Some(village) = self.settlements.update_discovery(leader_pos) {
            if !self.mounts.horse_unlocked() {
                self.mounts.set_horse_unlocked(true);
                self.push_toast(
                    format!("Discovered {village}! Warhorse unlocked [H]!"),
                    3.8,
                );
            } else {
                self.push_toast(format!("Discovered {village}!"), 2.8);
            }
        }
        if let Some(clear_msg) = self
            .combat
            .update_camp_clears(self.camps.camps_mut(), &mut cslots)
        {
            self.audio.play_sfx(SfxId::QuestComplete, &mut self.mixer);
            self.push_toast(clear_msg, 3.6);
        }
        if self.story.is_stronghold_seal_broken() && !self.camps.is_stronghold_gate_open() {
            self.camps.set_stronghold_gate_open(true);
            self.push_toast("Ashfang Stronghold outer seal shattered!", 4.0);
        }
        self.story.sync_npc_beacons(&mut self.npcs);

        // Adaptive music selection.
        let desired_music = if self.combat.get_active_boss(leader_pos, 75.0).is_some() {
            MusicTrackId::Boss
        } else if self
            .combat
            .raiders()
            .iter()
            .any(|e| e.state != EnemyState::Dead && dist_2d(leader_pos.x, leader_pos.z, e.pos.x, e.pos.z) < 28.0)
        {
            MusicTrackId::Combat
        } else {
            MusicTrackId::Exploration
        };
        if desired_music != self.audio.active_music() {
            self.audio.set_music_track(desired_music, &mut self.mixer);
        }

        // Update articulated 19-bone chibi rigs.
        for i in 0..4 {
            let s = self.party.slots()[i];
            if s.mode == PartySlotMode::Open {
                continue;
            }
            let anim = if i == 0 && self.mounts.is_mounted() {
                ChibiAnimState::Mounted
            } else if s.dodge_timer > 0.0 {
                ChibiAnimState::DodgeRoll
            } else if s.flinch_timer > 0.0 {
                ChibiAnimState::HitFlinch
            } else if i == 0 && self.combat.hero_states()[0].blocking {
                ChibiAnimState::Block
            } else if s.move_speed_norm > 0.08 {
                ChibiAnimState::Run
            } else {
                ChibiAnimState::Idle
            };
            self.hero_rigs[i].set_anim_state(anim);
            self.hero_rigs[i].evaluate_pose(s.pos, s.yaw, s.move_speed_norm, clamped_dt);
        }

        // Update camera with nearby settlement/camp box collision pull-in.
        self.nearby_colliders.clear();
        self.settlements
            .gather_nearby_colliders(leader_pos, 60.0, &mut self.nearby_colliders);
        self.camps
            .gather_nearby_colliders(leader_pos, 60.0, &mut self.nearby_colliders);
        let cam_h_fn = |x: f32, z: f32| self.world.sample_height(x, z);
        self.camera.update(
            leader_pos,
            Some(&cam_h_fn),
            &[],
            &self.nearby_colliders,
            clamped_dt,
        );
    }

    pub fn quick_save_json(&self) -> Result<String, String> {
        let p = self.party.slots()[0];
        let hs = &self.combat.hero_states()[0];
        let snap = SaveSnapshot {
            world_seed: self.world.seed(),
            class_id: p.class_id as u8,
            level: p.level,
            xp: hs.xp,
            skill_points: hs.skill_points,
            player_pos: p.pos,
            equipped_weapon_id: hs.weapon_id as u8,
            skill_tree_mask: hs.skill_tree.unlocked_mask(),
            gold: self.story.gold(),
            blueprints: self.story.weapon_blueprints(),
            potion_upgrade_level: self.story.potion_upgrade_level(),
            potion_charges: self.story.potion_charges(),
            forge_tiers: *self.story.forge_tiers(),
            clue_mask: self.story.clue_mask(),
            regional_camps_revealed: self.story.regional_camps_revealed(),
            horse_unlocked: self.mounts.horse_unlocked(),
            drake_freed: self.mounts.drake_freed(),
            drake_unlocked: self.mounts.drake_unlocked(),
            stronghold_gate_open: self.camps.is_stronghold_gate_open(),
            epilogue_triggered: self.story.epilogue_triggered(),
            quests: self.story.quests().to_vec(),
        };
        serialize_snapshot(&snap).map_err(|e| format!("Save serialize failed: {e}"))
    }

    pub fn quick_load_json(&mut self, json: &str) -> Result<(), String> {
        let snap = deserialize_snapshot(json).map_err(|e| format!("Save parse failed: {e}"))?;
        let cls = HeroClassId::from_u8(snap.class_id);
        self.selected_class = cls;
        self.party.init_solo(cls, snap.player_pos, 0.0);
        let slot = &mut self.party.slots_mut()[0];
        slot.level = snap.level.max(1);

        let weapon_id = WeaponId::from_u8(snap.equipped_weapon_id);
        let hs = &mut self.combat.hero_states_mut()[0];
        hs.xp = snap.xp;
        hs.skill_points = snap.skill_points;
        hs.weapon_id = weapon_id;
        hs.skill_tree.set_unlocked_mask(snap.skill_tree_mask);

        self.story.restore_from_save(StorySaveData {
            gold: snap.gold,
            blueprints: snap.blueprints,
            potion_upgrade_level: snap.potion_upgrade_level,
            potion_charges: snap.potion_charges,
            forge_tiers: snap.forge_tiers,
            clue_mask: snap.clue_mask,
            regional_camps_revealed: snap.regional_camps_revealed,
            epilogue_triggered: snap.epilogue_triggered,
            quests: snap.quests,
        });
        self.mounts.set_horse_unlocked(snap.horse_unlocked);
        self.mounts.set_drake_freed(snap.drake_freed);
        self.mounts.set_drake_unlocked(snap.drake_unlocked);
        self.camps
            .set_stronghold_gate_open(snap.stronghold_gate_open);
        self.camera.snap_to(snap.player_pos);
        self.screen = AppScreen::Exploring;
        self.story.sync_npc_beacons(&mut self.npcs);
        self.push_toast("Save loaded!", 2.5);
        Ok(())
    }

    pub fn trigger_enemy_bark(&mut self, trigger: EnemyBarkTrigger) -> String {
        let line = self
            .dialogue
            .generate_enemy_bark(embercrest_core::types::AshfangTier::RaiderScout, trigger);
        let pos = self.party.slots()[0].pos + Vec3::new(0.0, 2.2, -4.0);
        self.dialogue.push_world_bark(ActiveBark {
            speaker: "Ashfang".to_string(),
            text: line.clone(),
            world_pos: pos,
            reg: VoiceRegisterKind::Enemy,
            age: 0.0,
            duration: 3.5,
            is_hero: false,
        });
        line
    }

    fn copy_to_combat_slots(party: &[PartyMemberSlot; 4]) -> [CombatHeroSlot; 4] {
        std::array::from_fn(|i| {
            let p = party[i];
            CombatHeroSlot {
                active: p.mode != PartySlotMode::Open,
                class_id: p.class_id,
                pos: p.pos,
                yaw: p.yaw,
                hp: p.hp,
                max_hp: p.max_hp,
                stamina: p.stamina,
                max_stamina: p.max_stamina,
                mana: p.mana,
                max_mana: p.max_mana,
                level: p.level,
                dodge_timer: p.dodge_timer,
                flinch_timer: p.flinch_timer,
            }
        })
    }

    fn copy_back_party_slots(src: &[CombatHeroSlot; 4], dst: &mut [PartyMemberSlot; 4]) {
        for i in 0..4 {
            dst[i].hp = src[i].hp;
            dst[i].max_hp = src[i].max_hp;
            dst[i].stamina = src[i].stamina;
            dst[i].max_stamina = src[i].max_stamina;
            dst[i].mana = src[i].mana;
            dst[i].max_mana = src[i].max_mana;
            dst[i].level = src[i].level;
        }
    }

    pub fn active_tint_color() -> ColorRgba {
        ColorRgba::new(255, 255, 255, 255)
    }
}
