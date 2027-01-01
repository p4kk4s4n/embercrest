use std::f32::consts::TAU;

use embercrest_combat::skill_tree::SkillBonuses;
use embercrest_core::math::{dist_2d, wrap_angle, ColorRgba};
use embercrest_render::ribbon_trail::RibbonTrail;
use embercrest_world::world_gen::WorldGen;
use glam::Vec3;
use serde::{Deserialize, Serialize};

use crate::chibi_rig::{DrakePoseParams, DrakeRigState, HorseRigState};

#[repr(u8)]
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq, Hash, Serialize, Deserialize)]
pub enum ActiveMount {
    #[default]
    None = 0,
    Horse = 1,
    SkyDrake = 2,
}

#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct ChainPylon {
    pub pos: Vec3,
    pub hp: f32,
    pub max_hp: f32,
    pub shattered: bool,
}

#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct MountStepInput {
    pub move_x: f32,
    pub move_z: f32,
    pub aim_yaw: f32,
    pub ascend_held: bool,
    pub descend_held: bool,
    pub drakefire_active: bool,
    pub dt: f32,
}

#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct MountStepOutput {
    pub step_hoof: bool,
    pub wing_flap: bool,
    pub rider_pos: Vec3,
    pub rider_yaw: f32,
}

/// Chibi Warhorse (23-bone) & Ember-Teal Sky-Drake (37-bone) traversal & taming system.
#[derive(Clone, Debug)]
pub struct MountSystem {
    active_mount: ActiveMount,
    horse_unlocked: bool,
    drake_freed: bool,
    drake_unlocked: bool,
    airborne: bool,
    pos: Vec3,
    stockade_pos: Vec3,
    yaw: f32,
    prev_yaw: f32,
    pitch: f32,
    bank_roll: f32,
    speed: f32,
    hoof_accum: f32,
    flap_accum: f32,
    drakefire_cd: f32,
    pylons: [ChainPylon; 3],
    pub horse_rig: HorseRigState,
    pub drake_rig: DrakeRigState,
    pub wing_trail_l: RibbonTrail,
    pub wing_trail_r: RibbonTrail,
}

impl Default for MountSystem {
    fn default() -> Self {
        Self::new()
    }
}

impl MountSystem {
    pub fn new() -> Self {
        let mut ms = Self {
            active_mount: ActiveMount::None,
            horse_unlocked: false,
            drake_freed: false,
            drake_unlocked: false,
            airborne: false,
            pos: Vec3::ZERO,
            stockade_pos: Vec3::new(1380.0, 20.0, -1380.0),
            yaw: 0.0,
            prev_yaw: 0.0,
            pitch: 0.0,
            bank_roll: 0.0,
            speed: 0.0,
            hoof_accum: 0.0,
            flap_accum: 0.0,
            drakefire_cd: 0.0,
            pylons: [ChainPylon::default(); 3],
            horse_rig: HorseRigState::new(),
            drake_rig: DrakeRigState::new(),
            wing_trail_l: RibbonTrail::new(16),
            wing_trail_r: RibbonTrail::new(16),
        };
        ms.init(Vec3::new(1380.0, 20.0, -1380.0));
        ms
    }

    pub fn init(&mut self, stockade_pit_pos: Vec3) {
        self.stockade_pos = stockade_pit_pos;
        for (i, pylon) in self.pylons.iter_mut().enumerate() {
            let ang = i as f32 * (TAU / 3.0);
            *pylon = ChainPylon {
                pos: stockade_pit_pos + Vec3::new(ang.cos() * 6.5, 0.0, ang.sin() * 6.5),
                hp: 80.0,
                max_hp: 80.0,
                shattered: false,
            };
        }
    }

    pub fn toggle_horse(&mut self, player_pos: Vec3, player_yaw: f32) -> bool {
        if !self.horse_unlocked {
            return false;
        }
        if self.active_mount == ActiveMount::Horse {
            self.dismount();
            false
        } else {
            self.active_mount = ActiveMount::Horse;
            self.airborne = false;
            self.pos = player_pos;
            self.yaw = player_yaw;
            self.prev_yaw = player_yaw;
            self.pitch = 0.0;
            self.bank_roll = 0.0;
            true
        }
    }

    pub fn toggle_sky_drake(&mut self, player_pos: Vec3, player_yaw: f32) -> bool {
        if !self.drake_unlocked {
            return false;
        }
        if self.active_mount == ActiveMount::SkyDrake {
            self.dismount();
            false
        } else {
            self.active_mount = ActiveMount::SkyDrake;
            self.airborne = false;
            self.pos = player_pos;
            self.yaw = player_yaw;
            self.prev_yaw = player_yaw;
            self.pitch = 0.0;
            self.bank_roll = 0.0;
            true
        }
    }

    pub fn dismount(&mut self) {
        self.active_mount = ActiveMount::None;
        self.airborne = false;
        self.speed = 0.0;
        self.pitch = 0.0;
        self.bank_roll = 0.0;
    }

    pub fn damage_chain_pylons(
        &mut self,
        attack_pos: Vec3,
        radius: f32,
        dmg: f32,
    ) -> Option<String> {
        if self.drake_freed {
            return None;
        }
        let mut hit_any = false;
        for pylon in &mut self.pylons {
            if pylon.shattered {
                continue;
            }
            if dist_2d(attack_pos.x, attack_pos.z, pylon.pos.x, pylon.pos.z) <= radius {
                pylon.hp = (pylon.hp - dmg).max(0.0);
                hit_any = true;
                if pylon.hp <= 0.0 {
                    pylon.shattered = true;
                }
            }
        }
        if !hit_any {
            return None;
        }
        let left = self.pylons_remaining();
        if left == 0 {
            self.drake_freed = true;
            Some("All 3 chain pylons shattered! Calm the Sky-Drake [E]!".to_string())
        } else {
            Some(format!("Chain pylon damaged! {left} remaining."))
        }
    }

    pub fn try_tame_freed_drake(&mut self, player_pos: Vec3) -> Option<String> {
        if !self.drake_freed || self.drake_unlocked {
            return None;
        }
        if dist_2d(
            player_pos.x,
            player_pos.z,
            self.stockade_pos.x,
            self.stockade_pos.z,
        ) <= 12.0
        {
            self.drake_unlocked = true;
            Some("Ember-Teal Sky-Drake tamed! Press [G] to summon & fly!".to_string())
        } else {
            None
        }
    }

    pub fn update(
        &mut self,
        input: &MountStepInput,
        sb: &SkillBonuses,
        world: &WorldGen,
    ) -> MountStepOutput {
        let dt = input.dt.max(1e-4);
        self.drakefire_cd = (self.drakefire_cd - dt).max(0.0);
        let mut out = MountStepOutput {
            rider_pos: self.pos,
            rider_yaw: self.yaw,
            ..MountStepOutput::default()
        };

        if self.active_mount == ActiveMount::None {
            self.wing_trail_l.update(dt);
            self.wing_trail_r.update(dt);
            return out;
        }

        let move_mag = (input.move_x * input.move_x + input.move_z * input.move_z)
            .sqrt()
            .clamp(0.0, 1.0);
        if move_mag > 0.08 {
            let local_yaw = (-input.move_x).atan2(input.move_z);
            let target_yaw = wrap_angle(input.aim_yaw + local_yaw);
            let delta = wrap_angle(target_yaw - self.yaw);
            let turn_speed = if self.active_mount == ActiveMount::Horse {
                5.8
            } else {
                4.2
            };
            self.yaw = wrap_angle(self.yaw + delta * (turn_speed * dt).min(1.0));
        }

        let turn_rate = wrap_angle(self.yaw - self.prev_yaw) / dt;
        self.prev_yaw = self.yaw;
        self.bank_roll = (-turn_rate * 0.16).clamp(-0.55, 0.55);

        let (road_w, _) = world.sample_road_weight(self.pos.x, self.pos.z);
        let road_boost = if road_w > 0.25 && self.active_mount == ActiveMount::Horse {
            1.28
        } else {
            1.0
        };

        let max_speed = match (self.active_mount, self.airborne) {
            (ActiveMount::Horse, _) => 17.5 * sb.move_speed_mult * road_boost,
            (ActiveMount::SkyDrake, true) => 28.0 * sb.move_speed_mult,
            (ActiveMount::SkyDrake, false) => 12.5 * sb.move_speed_mult,
            (ActiveMount::None, _) => 0.0,
        };
        let target_speed = move_mag * max_speed;
        self.speed += (target_speed - self.speed) * (6.5 * dt).min(1.0);

        let fwd = Vec3::new(self.yaw.sin(), 0.0, self.yaw.cos());
        self.pos += fwd * (self.speed * dt);
        let ground_y = world.sample_height(self.pos.x, self.pos.z);

        match self.active_mount {
            ActiveMount::Horse => {
                self.pos.y = ground_y;
                self.pitch = 0.0;
                if self.speed > 1.5 {
                    self.hoof_accum += dt * (self.speed / 5.0);
                    if self.hoof_accum >= 1.0 {
                        self.hoof_accum = 0.0;
                        out.step_hoof = true;
                    }
                }
                self.horse_rig
                    .evaluate(self.pos, self.yaw, self.speed, turn_rate, dt);
                out.rider_pos = self.pos + Vec3::Y * self.rider_seat_offset_y();
            }
            ActiveMount::SkyDrake => {
                if input.ascend_held {
                    self.airborne = true;
                    self.pos.y += 14.0 * dt;
                    self.pitch = (self.pitch + (0.28 - self.pitch) * 5.0 * dt).clamp(-0.5, 0.5);
                } else if self.airborne && input.descend_held {
                    self.pos.y -= 13.0 * dt;
                    self.pitch = (self.pitch + (-0.28 - self.pitch) * 5.0 * dt).clamp(-0.5, 0.5);
                    if self.pos.y <= ground_y + 0.15 {
                        self.pos.y = ground_y;
                        self.airborne = false;
                        self.pitch = 0.0;
                    }
                } else if self.airborne {
                    self.pos.y = self.pos.y.max(ground_y + 1.5);
                    self.pitch *= 1.0 - (4.0 * dt).min(1.0);
                } else {
                    self.pos.y = ground_y;
                    self.pitch = 0.0;
                }

                if self.airborne {
                    self.flap_accum += dt * 1.9;
                    if self.flap_accum >= 1.0 {
                        self.flap_accum = 0.0;
                        out.wing_flap = true;
                    }
                    let tip_col = ColorRgba::new(255, 224, 152, 180);
                    let edge_col = ColorRgba::new(255, 168, 72, 90);
                    let right = Vec3::new(self.yaw.cos(), 0.0, -self.yaw.sin());
                    let l_tip = self.pos - right * 2.4 + Vec3::Y * 1.2;
                    let r_tip = self.pos + right * 2.4 + Vec3::Y * 1.2;
                    self.wing_trail_l
                        .emit(l_tip, l_tip - fwd * 0.6, tip_col, edge_col, 0.35);
                    self.wing_trail_r
                        .emit(r_tip, r_tip - fwd * 0.6, tip_col, edge_col, 0.35);
                }
                self.wing_trail_l.update(dt);
                self.wing_trail_r.update(dt);

                self.drake_rig.evaluate(DrakePoseParams {
                    pos: self.pos,
                    yaw: self.yaw,
                    pitch: self.pitch,
                    bank_roll: self.bank_roll,
                    speed: self.speed,
                    turn_rate,
                    airborne: self.airborne,
                    drakefire_active: input.drakefire_active,
                    dt,
                });
                out.rider_pos = self.pos + Vec3::Y * self.rider_seat_offset_y();
            }
            ActiveMount::None => {}
        }

        out.rider_yaw = self.yaw;
        out
    }

    pub fn active_mount(&self) -> ActiveMount {
        self.active_mount
    }

    pub fn is_mounted(&self) -> bool {
        self.active_mount != ActiveMount::None
    }

    pub fn is_airborne(&self) -> bool {
        self.airborne
    }

    pub fn flight_fov_offset(&self) -> f32 {
        if self.active_mount == ActiveMount::SkyDrake && self.airborne {
            14.0
        } else {
            0.0
        }
    }

    pub fn rider_seat_offset_y(&self) -> f32 {
        match self.active_mount {
            ActiveMount::Horse => 1.05,
            ActiveMount::SkyDrake => 1.18,
            ActiveMount::None => 0.0,
        }
    }

    pub fn pylons_remaining(&self) -> usize {
        self.pylons.iter().filter(|p| !p.shattered).count()
    }

    pub fn horse_unlocked(&self) -> bool {
        self.horse_unlocked
    }

    pub fn set_horse_unlocked(&mut self, v: bool) {
        self.horse_unlocked = v;
    }

    pub fn drake_freed(&self) -> bool {
        self.drake_freed
    }

    pub fn set_drake_freed(&mut self, v: bool) {
        self.drake_freed = v;
    }

    pub fn drake_unlocked(&self) -> bool {
        self.drake_unlocked
    }

    pub fn set_drake_unlocked(&mut self, v: bool) {
        self.drake_unlocked = v;
    }

    pub fn mount_pos(&self) -> Vec3 {
        self.pos
    }

    pub fn stockade_pos(&self) -> Vec3 {
        self.stockade_pos
    }

    pub fn pylons(&self) -> &[ChainPylon; 3] {
        &self.pylons
    }

    pub fn drakefire_cooldown(&self) -> f32 {
        self.drakefire_cd
    }

    pub fn set_drakefire_cooldown(&mut self, c: f32) {
        self.drakefire_cd = c;
    }
}
