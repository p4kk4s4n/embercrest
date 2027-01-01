use embercrest_core::types::WeaponId;
use serde::{Deserialize, Serialize};

#[repr(u8)]
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq, Hash, Serialize, Deserialize)]
pub enum WeaponTakeKind {
    #[default]
    Primary = 0,
    Secondary = 1,
    Finisher = 2,
    ParryBlock = 3,
}

impl WeaponTakeKind {
    pub const fn from_take_num(take_num: u32) -> Self {
        match (take_num.saturating_sub(1)) % 4 {
            1 => WeaponTakeKind::Secondary,
            2 => WeaponTakeKind::Finisher,
            3 => WeaponTakeKind::ParryBlock,
            _ => WeaponTakeKind::Primary,
        }
    }
}

#[derive(Clone, Debug, PartialEq, Serialize, Deserialize)]
pub struct WeaponCueEntry {
    pub take_num: u32,
    pub weapon_id: WeaponId,
    pub take_kind: WeaponTakeKind,
    pub take_name: String,
    pub start_sec: f32,
    pub end_sec: f32,
    pub duration_sec: f32,
}

/// Parses `assets/audio/sfx/9weapons_36takes_cuesheet.csv` (9 weapons x 4 takes).
#[derive(Clone, Debug, Default, PartialEq)]
pub struct WeaponCueSheet {
    entries: Vec<WeaponCueEntry>,
}

impl WeaponCueSheet {
    pub fn parse_csv(csv: &str) -> Result<Self, String> {
        let mut entries = Vec::new();
        for (line_idx, raw_line) in csv.lines().enumerate() {
            let line = raw_line.trim();
            if line.is_empty() || line_idx == 0 {
                continue;
            }
            let cols: Vec<&str> = line.split(',').collect();
            if cols.len() < 7 {
                return Err(format!("Row {} has {} columns (expected >= 7)", line_idx + 1, cols.len()));
            }
            let take_num = cols[0]
                .trim()
                .parse::<u32>()
                .map_err(|e| format!("Invalid take_num on row {}: {e}", line_idx + 1))?;
            let csv_weapon_id = cols[1]
                .trim()
                .parse::<u8>()
                .map_err(|e| format!("Invalid weapon_id on row {}: {e}", line_idx + 1))?;
            if !(1..=9).contains(&csv_weapon_id) {
                return Err(format!("weapon_id {csv_weapon_id} out of range 1..=9"));
            }
            let start_sec = cols[4]
                .trim()
                .parse::<f32>()
                .map_err(|e| format!("Invalid start_sec on row {}: {e}", line_idx + 1))?;
            let end_sec = cols[5]
                .trim()
                .parse::<f32>()
                .map_err(|e| format!("Invalid end_sec on row {}: {e}", line_idx + 1))?;
            let duration_sec = cols[6]
                .trim()
                .parse::<f32>()
                .map_err(|e| format!("Invalid duration_sec on row {}: {e}", line_idx + 1))?;

            entries.push(WeaponCueEntry {
                take_num,
                weapon_id: WeaponId::from_u8(csv_weapon_id - 1),
                take_kind: WeaponTakeKind::from_take_num(take_num),
                take_name: cols[3].trim().to_string(),
                start_sec,
                end_sec,
                duration_sec,
            });
        }
        Ok(Self { entries })
    }

    pub fn get_cue(&self, weapon: WeaponId, kind: WeaponTakeKind) -> Option<&WeaponCueEntry> {
        self.entries
            .iter()
            .find(|e| e.weapon_id == weapon && e.take_kind == kind)
    }

    pub fn entries(&self) -> &[WeaponCueEntry] {
        &self.entries
    }
}
