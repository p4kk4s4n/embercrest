use embercrest_core::config::{OAKHAVEN_WORLD_X, OAKHAVEN_WORLD_Z, WORLD_SEED};
use embercrest_core::types::WEAPON_COUNT;
use glam::Vec3;
use serde::{Deserialize, Serialize};

use crate::story::QuestState;

#[derive(Clone, Debug, PartialEq, Serialize, Deserialize)]
pub struct SaveSnapshot {
    pub world_seed: u64,
    pub class_id: u8,
    pub level: i32,
    pub xp: i32,
    pub skill_points: i32,
    pub player_pos: Vec3,
    pub equipped_weapon_id: u8,
    pub skill_tree_mask: u32,
    pub gold: i32,
    pub blueprints: i32,
    pub potion_upgrade_level: i32,
    pub potion_charges: i32,
    pub forge_tiers: [i32; WEAPON_COUNT],
    pub clue_mask: u16,
    pub regional_camps_revealed: bool,
    pub horse_unlocked: bool,
    pub drake_freed: bool,
    pub drake_unlocked: bool,
    pub stronghold_gate_open: bool,
    pub epilogue_triggered: bool,
    pub quests: Vec<QuestState>,
}

impl Default for SaveSnapshot {
    fn default() -> Self {
        Self {
            world_seed: WORLD_SEED,
            class_id: 0,
            level: 1,
            xp: 0,
            skill_points: 2,
            player_pos: Vec3::new(OAKHAVEN_WORLD_X, 2.5, OAKHAVEN_WORLD_Z + 6.0),
            equipped_weapon_id: 0,
            skill_tree_mask: 0,
            gold: 60,
            blueprints: 1,
            potion_upgrade_level: 0,
            potion_charges: 3,
            forge_tiers: [1; WEAPON_COUNT],
            clue_mask: 0,
            regional_camps_revealed: false,
            horse_unlocked: false,
            drake_freed: false,
            drake_unlocked: false,
            stronghold_gate_open: false,
            epilogue_triggered: false,
            quests: Vec::new(),
        }
    }
}

pub fn serialize_snapshot(snap: &SaveSnapshot) -> Result<String, serde_json::Error> {
    serde_json::to_string_pretty(snap)
}

pub fn deserialize_snapshot(json: &str) -> Result<SaveSnapshot, serde_json::Error> {
    serde_json::from_str(json)
}

#[cfg(not(target_arch = "wasm32"))]
pub fn write_save_file(path: &str, snap: &SaveSnapshot) -> std::io::Result<()> {
    let json = serialize_snapshot(snap)
        .map_err(|e| std::io::Error::new(std::io::ErrorKind::InvalidData, e))?;
    std::fs::write(path, json)
}

#[cfg(not(target_arch = "wasm32"))]
pub fn read_save_file(path: &str) -> std::io::Result<SaveSnapshot> {
    let text = std::fs::read_to_string(path)?;
    deserialize_snapshot(&text)
        .map_err(|e| std::io::Error::new(std::io::ErrorKind::InvalidData, e))
}
