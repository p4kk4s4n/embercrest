use std::fmt;

use bitflags::bitflags;
use serde::{Deserialize, Serialize};

use crate::math::RAD2DEG;

bitflags! {
    /// Canonical action bitmask matching ARCHITECTURE.md.
    #[derive(Clone, Copy, Debug, Default, PartialEq, Eq, Hash, Serialize, Deserialize)]
    pub struct ActionBits: u16 {
        const NONE      = 0;
        const ATTACK    = 1;
        const HEAVY     = 1 << 1;
        const SPELL1    = 1 << 2;
        const SPELL2    = 1 << 3;
        const SPELL3    = 1 << 4;
        const BLOCK     = 1 << 5;
        const PARRY_TAP = 1 << 6;
        const DODGE     = 1 << 7;
        const HORSE     = 1 << 8;
        const DRAGON    = 1 << 9;
        const FLY_UP    = 1 << 10;
        const FLY_DOWN  = 1 << 11;
        const INTERACT  = 1 << 12;
        const RIPOSTE   = 1 << 13;
        const FLASK     = 1 << 14;
    }
}

/// Frozen 20-byte packed deterministic input frame (ARCHITECTURE.md).
#[repr(C, packed)]
#[derive(Clone, Copy, Default)]
pub struct PlayerInputFrame {
    pub tick: u32,
    pub slot_index: u8,
    pub class_id: u8,
    pub move_x: i16,
    pub move_z: i16,
    pub aim_yaw_deg10: i16,
    pub aim_pitch_deg10: i16,
    pub action_bits: u16,
    pub state_checksum: u32,
}

const _: () = assert!(std::mem::size_of::<PlayerInputFrame>() == 20);

impl fmt::Debug for PlayerInputFrame {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        let tick = self.tick;
        let slot_index = self.slot_index;
        let class_id = self.class_id;
        let move_x = self.move_x;
        let move_z = self.move_z;
        let aim_yaw_deg10 = self.aim_yaw_deg10;
        let aim_pitch_deg10 = self.aim_pitch_deg10;
        let action_bits = self.action_bits;
        let state_checksum = self.state_checksum;
        f.debug_struct("PlayerInputFrame")
            .field("tick", &tick)
            .field("slot_index", &slot_index)
            .field("class_id", &class_id)
            .field("move_x", &move_x)
            .field("move_z", &move_z)
            .field("aim_yaw_deg10", &aim_yaw_deg10)
            .field("aim_pitch_deg10", &aim_pitch_deg10)
            .field("action_bits", &action_bits)
            .field("state_checksum", &state_checksum)
            .finish()
    }
}

impl PartialEq for PlayerInputFrame {
    fn eq(&self, other: &Self) -> bool {
        self.serialize() == other.serialize()
    }
}

impl Eq for PlayerInputFrame {}

impl PlayerInputFrame {
    pub fn quantize_axis(v: f32) -> i16 {
        (v.clamp(-1.0, 1.0) * 32_767.0).round() as i16
    }

    pub fn dequantize_axis(q: i16) -> f32 {
        (q as f32 / 32_767.0).clamp(-1.0, 1.0)
    }

    pub fn quantize_angle_deg10(rad: f32) -> i16 {
        let deg10 = (rad * RAD2DEG * 10.0).round();
        deg10.clamp(i16::MIN as f32, i16::MAX as f32) as i16
    }

    pub fn dequantize_angle_deg10(q: i16) -> f32 {
        (q as f32 * 0.1).to_radians()
    }

    pub fn actions(&self) -> ActionBits {
        let bits = self.action_bits;
        ActionBits::from_bits_truncate(bits)
    }

    pub fn set_actions(&mut self, actions: ActionBits) {
        self.action_bits = actions.bits();
    }

    pub fn serialize(&self) -> [u8; 20] {
        let tick = self.tick;
        let slot_index = self.slot_index;
        let class_id = self.class_id;
        let move_x = self.move_x;
        let move_z = self.move_z;
        let aim_yaw_deg10 = self.aim_yaw_deg10;
        let aim_pitch_deg10 = self.aim_pitch_deg10;
        let action_bits = self.action_bits;
        let state_checksum = self.state_checksum;

        let mut out = [0u8; 20];
        out[0..4].copy_from_slice(&tick.to_le_bytes());
        out[4] = slot_index;
        out[5] = class_id;
        out[6..8].copy_from_slice(&move_x.to_le_bytes());
        out[8..10].copy_from_slice(&move_z.to_le_bytes());
        out[10..12].copy_from_slice(&aim_yaw_deg10.to_le_bytes());
        out[12..14].copy_from_slice(&aim_pitch_deg10.to_le_bytes());
        out[14..16].copy_from_slice(&action_bits.to_le_bytes());
        out[16..20].copy_from_slice(&state_checksum.to_le_bytes());
        out
    }

    pub fn deserialize(bytes: &[u8; 20]) -> Self {
        Self {
            tick: u32::from_le_bytes([bytes[0], bytes[1], bytes[2], bytes[3]]),
            slot_index: bytes[4],
            class_id: bytes[5],
            move_x: i16::from_le_bytes([bytes[6], bytes[7]]),
            move_z: i16::from_le_bytes([bytes[8], bytes[9]]),
            aim_yaw_deg10: i16::from_le_bytes([bytes[10], bytes[11]]),
            aim_pitch_deg10: i16::from_le_bytes([bytes[12], bytes[13]]),
            action_bits: u16::from_le_bytes([bytes[14], bytes[15]]),
            state_checksum: u32::from_le_bytes([bytes[16], bytes[17], bytes[18], bytes[19]]),
        }
    }
}

/// Rolling 32-bit FNV-1a checksum used for deterministic state verification.
pub fn fnv1a_32(data: &[u8]) -> u32 {
    let mut hash: u32 = 0x811C_9DC5;
    for &byte in data {
        hash ^= byte as u32;
        hash = hash.wrapping_mul(0x0100_0193);
    }
    hash
}
