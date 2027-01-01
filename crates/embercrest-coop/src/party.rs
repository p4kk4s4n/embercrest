use embercrest_core::config::DODGE_ROLL_DURATION;
use embercrest_core::input::{ActionBits, PlayerInputFrame};
use embercrest_core::math::{dist_2d, wrap_angle};
use embercrest_core::rig_contract::HeroClassId;
use embercrest_entities::player_class::{complementary_party_classes, get_hero_class_def};
use glam::Vec3;
use serde::{Deserialize, Serialize};

#[repr(u8)]
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq, Hash, Serialize, Deserialize)]
pub enum PartySlotMode {
    #[default]
    Open = 0,
    LocalPlayer = 1,
    AiCompanion = 2,
    RemotePeer = 3,
}

#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct PartyMemberSlot {
    pub slot_index: u8,
    pub mode: PartySlotMode,
    pub class_id: HeroClassId,
    pub connected: bool,
    pub pos: Vec3,
    pub vel_y: f32,
    pub grounded: bool,
    pub yaw: f32,
    pub move_speed_norm: f32,
    pub hp: f32,
    pub max_hp: f32,
    pub stamina: f32,
    pub max_stamina: f32,
    pub mana: f32,
    pub max_mana: f32,
    pub level: i32,
    pub dodge_timer: f32,
    pub flinch_timer: f32,
    pub latest_input: PlayerInputFrame,
}

impl PartyMemberSlot {
    fn from_class(slot_index: u8, mode: PartySlotMode, class_id: HeroClassId, pos: Vec3) -> Self {
        let def = get_hero_class_def(class_id);
        Self {
            slot_index,
            mode,
            class_id,
            connected: mode != PartySlotMode::Open,
            pos,
            vel_y: 0.0,
            grounded: true,
            yaw: 0.0,
            move_speed_norm: 0.0,
            hp: def.max_hp,
            max_hp: def.max_hp,
            stamina: def.max_stamina,
            max_stamina: def.max_stamina,
            mana: def.max_mana,
            max_mana: def.max_mana,
            level: 1,
            dodge_timer: 0.0,
            flinch_timer: 0.0,
            latest_input: PlayerInputFrame::default(),
        }
    }
}

/// 4-slot D&D party session driven purely by packed 20-byte `PlayerInputFrame` commands.
#[derive(Clone, Debug)]
pub struct PartySession {
    slots: [PartyMemberSlot; 4],
    ai_enabled: bool,
}

impl Default for PartySession {
    fn default() -> Self {
        Self::new()
    }
}

impl PartySession {
    pub fn new() -> Self {
        Self {
            slots: std::array::from_fn(|i| {
                PartyMemberSlot::from_class(
                    i as u8,
                    PartySlotMode::Open,
                    HeroClassId::VanguardKnight,
                    Vec3::ZERO,
                )
            }),
            ai_enabled: false,
        }
    }

    pub fn init_solo(&mut self, class_id: HeroClassId, pos: Vec3, yaw: f32) {
        self.ai_enabled = false;
        let mut leader = PartyMemberSlot::from_class(0, PartySlotMode::LocalPlayer, class_id, pos);
        leader.yaw = yaw;
        self.slots[0] = leader;
        for i in 1..4 {
            self.slots[i] = PartyMemberSlot::from_class(
                i as u8,
                PartySlotMode::Open,
                HeroClassId::VanguardKnight,
                pos,
            );
        }
    }

    pub fn toggle_ai_companions(&mut self) -> bool {
        self.ai_enabled = !self.ai_enabled;
        let leader = self.slots[0];
        let roles = complementary_party_classes(leader.class_id);
        let offsets = [
            Vec3::new(-2.8, 0.0, -2.4),
            Vec3::new(2.8, 0.0, -2.4),
            Vec3::new(0.0, 0.0, -4.0),
        ];
        for i in 0..3 {
            let slot_idx = i + 1;
            if self.slots[slot_idx].mode == PartySlotMode::RemotePeer {
                continue;
            }
            if self.ai_enabled {
                let mut m = PartyMemberSlot::from_class(
                    slot_idx as u8,
                    PartySlotMode::AiCompanion,
                    roles[i],
                    leader.pos + offsets[i],
                );
                m.yaw = leader.yaw;
                self.slots[slot_idx] = m;
            } else {
                self.slots[slot_idx] = PartyMemberSlot::from_class(
                    slot_idx as u8,
                    PartySlotMode::Open,
                    roles[i],
                    leader.pos,
                );
            }
        }
        self.ai_enabled
    }

    pub fn apply_input_frame<F: Fn(f32, f32) -> f32>(
        &mut self,
        frame: &PlayerInputFrame,
        height_fn: &F,
        dt: f32,
    ) {
        let slot_idx = frame.slot_index as usize;
        if slot_idx >= 4 || self.slots[slot_idx].mode == PartySlotMode::Open {
            return;
        }
        let slot = &mut self.slots[slot_idx];
        slot.latest_input = *frame;
        slot.dodge_timer = (slot.dodge_timer - dt).max(0.0);
        slot.flinch_timer = (slot.flinch_timer - dt).max(0.0);

        let mx = PlayerInputFrame::dequantize_axis(frame.move_x);
        let mz = PlayerInputFrame::dequantize_axis(frame.move_z);
        let aim_yaw = PlayerInputFrame::dequantize_angle_deg10(frame.aim_yaw_deg10);
        let def = get_hero_class_def(slot.class_id);

        if frame.actions().contains(ActionBits::DODGE)
            && slot.dodge_timer <= 0.0
            && slot.stamina >= 22.0
        {
            slot.dodge_timer = DODGE_ROLL_DURATION;
            slot.stamina -= 22.0;
        }

        let mag = (mx * mx + mz * mz).sqrt().clamp(0.0, 1.0);
        slot.move_speed_norm = mag;
        if mag > 0.05 {
            let dir_yaw = wrap_angle(aim_yaw + (-mx).atan2(mz));
            slot.yaw = dir_yaw;
            let spd = def.move_speed * if slot.dodge_timer > 0.0 { 1.65 } else { 1.0 };
            slot.pos.x += dir_yaw.sin() * mag * spd * dt;
            slot.pos.z += dir_yaw.cos() * mag * spd * dt;
        }
        slot.pos.y = height_fn(slot.pos.x, slot.pos.z);
        slot.stamina = (slot.stamina + 18.0 * dt).min(slot.max_stamina);
        slot.mana = (slot.mana + 10.0 * dt).min(slot.max_mana);
    }

    pub fn update_ai_companions<F: Fn(f32, f32) -> f32>(
        &mut self,
        height_fn: &F,
        tick: u32,
        dt: f32,
    ) {
        if !self.ai_enabled {
            return;
        }
        let leader = self.slots[0];
        let fwd = Vec3::new(leader.yaw.sin(), 0.0, leader.yaw.cos());
        let right = Vec3::new(-fwd.z, 0.0, fwd.x);
        let form = [
            -right * 2.8 - fwd * 2.4,
            right * 2.8 - fwd * 2.4,
            -fwd * 4.0,
        ];

        for (i, offset) in form.iter().enumerate() {
            let slot_idx = i + 1;
            if self.slots[slot_idx].mode != PartySlotMode::AiCompanion {
                continue;
            }
            let target = leader.pos + *offset;
            let cur = self.slots[slot_idx].pos;
            let d = dist_2d(cur.x, cur.z, target.x, target.z);
            let (mx, mz, yaw) = if d > 0.8 {
                let dx = (target.x - cur.x) / d;
                let dz = (target.z - cur.z) / d;
                let speed = (d / 4.0).clamp(0.4, 1.0);
                (dx * speed, dz * speed, 0.0)
            } else {
                (0.0, 0.0, leader.yaw)
            };
            let frame = PlayerInputFrame {
                tick,
                slot_index: slot_idx as u8,
                class_id: self.slots[slot_idx].class_id as u8,
                move_x: PlayerInputFrame::quantize_axis(mx),
                move_z: PlayerInputFrame::quantize_axis(mz),
                aim_yaw_deg10: PlayerInputFrame::quantize_angle_deg10(yaw),
                aim_pitch_deg10: 0,
                action_bits: 0,
                state_checksum: 0,
            };
            self.apply_input_frame(&frame, height_fn, dt);
        }
    }

    pub fn slots(&self) -> &[PartyMemberSlot; 4] {
        &self.slots
    }

    pub fn slots_mut(&mut self) -> &mut [PartyMemberSlot; 4] {
        &mut self.slots
    }

    pub fn has_ai_companions(&self) -> bool {
        self.ai_enabled
    }
}
