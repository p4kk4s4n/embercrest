use embercrest_core::math::{ColorRgba, SpringDamper};
use embercrest_core::rig_contract::{
    BoneId, DrakeBoneId, HorseBoneId, SocketId, BONE_COUNT, DRAKE_BONE_COUNT, HORSE_BONE_COUNT,
};
use glam::{EulerRot, Mat4, Quat, Vec3};

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct BoneTransform {
    pub local_pos: Vec3,
    pub local_rot: Quat,
    pub local_scale: Vec3,
}

impl Default for BoneTransform {
    fn default() -> Self {
        Self::identity()
    }
}

impl BoneTransform {
    pub const fn identity() -> Self {
        Self {
            local_pos: Vec3::ZERO,
            local_rot: Quat::IDENTITY,
            local_scale: Vec3::ONE,
        }
    }

    pub fn lerp(self, other: Self, t: f32) -> Self {
        let u = t.clamp(0.0, 1.0);
        Self {
            local_pos: self.local_pos.lerp(other.local_pos, u),
            local_rot: self.local_rot.slerp(other.local_rot, u),
            local_scale: self.local_scale.lerp(other.local_scale, u),
        }
    }

    pub fn to_mat4(self) -> Mat4 {
        Mat4::from_scale_rotation_translation(
            self.local_scale,
            self.local_rot.normalize(),
            self.local_pos,
        )
    }
}

#[derive(Clone, Copy, Debug, Default, PartialEq, Eq, Hash)]
pub enum ChibiAnimState {
    #[default]
    Idle,
    Run,
    LightSlash(u8),
    HeavySlash,
    Riposte,
    Block,
    Parry,
    CastSkill,
    DodgeRoll,
    HitFlinch,
    CampfireSeated,
    Mounted,
}

/// 19-bone articulated chibi humanoid rig with explicit Elbow & Knee flexion.
#[derive(Clone, Debug)]
pub struct ChibiRigState {
    anim_state: ChibiAnimState,
    prev_state: ChibiAnimState,
    blend_t: f32,
    anim_time: f32,
    cape_spring: SpringDamper,
    squash_spring: SpringDamper,
    flash_color: ColorRgba,
    flash_timer: f32,
    local_poses: [BoneTransform; BONE_COUNT],
    world_mats: [Mat4; BONE_COUNT],
}

impl Default for ChibiRigState {
    fn default() -> Self {
        Self::new()
    }
}

impl ChibiRigState {
    pub fn new() -> Self {
        Self {
            anim_state: ChibiAnimState::Idle,
            prev_state: ChibiAnimState::Idle,
            blend_t: 1.0,
            anim_time: 0.0,
            cape_spring: SpringDamper::new(0.0),
            squash_spring: SpringDamper::new(1.0),
            flash_color: ColorRgba::new(255, 255, 255, 255),
            flash_timer: 0.0,
            local_poses: [BoneTransform::identity(); BONE_COUNT],
            world_mats: [Mat4::IDENTITY; BONE_COUNT],
        }
    }

    pub fn set_anim_state(&mut self, state: ChibiAnimState) {
        if state != self.anim_state {
            self.prev_state = self.anim_state;
            self.anim_state = state;
            self.blend_t = 0.0;
        }
    }

    pub fn anim_state(&self) -> ChibiAnimState {
        self.anim_state
    }

    pub fn trigger_flash(&mut self, color: ColorRgba, duration: f32) {
        self.flash_color = color;
        self.flash_timer = duration;
    }

    pub fn flash_state(&self) -> Option<ColorRgba> {
        if self.flash_timer > 0.0 {
            Some(self.flash_color)
        } else {
            None
        }
    }

    fn base_pose() -> [BoneTransform; BONE_COUNT] {
        let mut p = [BoneTransform::identity(); BONE_COUNT];
        p[BoneId::Pelvis as usize].local_pos = Vec3::new(0.0, 0.44, 0.0);
        p[BoneId::Torso as usize].local_pos = Vec3::new(0.0, 0.24, 0.0);
        p[BoneId::Head as usize].local_pos = Vec3::new(0.0, 0.46, 0.0);
        p[BoneId::CapeRoot as usize].local_pos = Vec3::new(0.0, 0.34, -0.22);

        p[BoneId::ShoulderL as usize].local_pos = Vec3::new(-0.32, 0.28, 0.0);
        p[BoneId::UpperArmL as usize].local_pos = Vec3::new(-0.08, -0.10, 0.0);
        p[BoneId::ElbowL as usize].local_pos = Vec3::new(0.0, -0.16, 0.0);
        p[BoneId::HandL as usize].local_pos = Vec3::new(0.0, -0.15, 0.0);

        p[BoneId::ShoulderR as usize].local_pos = Vec3::new(0.32, 0.28, 0.0);
        p[BoneId::UpperArmR as usize].local_pos = Vec3::new(0.08, -0.10, 0.0);
        p[BoneId::ElbowR as usize].local_pos = Vec3::new(0.0, -0.16, 0.0);
        p[BoneId::HandR as usize].local_pos = Vec3::new(0.0, -0.15, 0.0);

        p[BoneId::HipL as usize].local_pos = Vec3::new(-0.15, -0.04, 0.0);
        p[BoneId::KneeL as usize].local_pos = Vec3::new(0.0, -0.20, 0.0);
        p[BoneId::FootL as usize].local_pos = Vec3::new(0.0, -0.20, 0.04);

        p[BoneId::HipR as usize].local_pos = Vec3::new(0.15, -0.04, 0.0);
        p[BoneId::KneeR as usize].local_pos = Vec3::new(0.0, -0.20, 0.0);
        p[BoneId::FootR as usize].local_pos = Vec3::new(0.0, -0.20, 0.04);
        p
    }

    fn sample_pose(state: ChibiAnimState, t: f32, speed: f32) -> [BoneTransform; BONE_COUNT] {
        let mut p = Self::base_pose();
        let rx = |a: f32| Quat::from_rotation_x(a);
        let rxyz = |x: f32, y: f32, z: f32| Quat::from_euler(EulerRot::XYZ, x, y, z);

        match state {
            ChibiAnimState::Idle => {
                let breathe = (t * 2.6).sin();
                p[BoneId::Pelvis as usize].local_pos.y += breathe * 0.018;
                p[BoneId::Torso as usize].local_rot = rx(breathe * 0.03);
                p[BoneId::ElbowL as usize].local_rot = rx(-0.28);
                p[BoneId::ElbowR as usize].local_rot = rx(-0.34);
                p[BoneId::KneeL as usize].local_rot = rx(0.06);
                p[BoneId::KneeR as usize].local_rot = rx(0.06);
            }
            ChibiAnimState::Run => {
                let ph = t * 11.5 * (0.65 + speed * 0.55);
                let swing = ph.sin();
                let bounce = (ph * 2.0).abs().sin() * 0.065;
                p[BoneId::Pelvis as usize].local_pos.y += bounce;
                p[BoneId::Torso as usize].local_rot = rxyz(0.18, -swing * 0.14, 0.0);

                // Arms with pronounced elbow hinge flexion.
                p[BoneId::UpperArmL as usize].local_rot = rx(-swing * 0.72);
                p[BoneId::ElbowL as usize].local_rot = rx(-0.65 - swing.max(0.0) * 0.45);
                p[BoneId::UpperArmR as usize].local_rot = rx(swing * 0.72);
                p[BoneId::ElbowR as usize].local_rot = rx(-0.65 - (-swing).max(0.0) * 0.45);

                // Legs with natural knee bend during stride recovery.
                p[BoneId::HipL as usize].local_rot = rx(swing * 0.68);
                p[BoneId::KneeL as usize].local_rot = rx(0.15 + (-swing).max(0.0) * 0.92);
                p[BoneId::HipR as usize].local_rot = rx(-swing * 0.68);
                p[BoneId::KneeR as usize].local_rot = rx(0.15 + swing.max(0.0) * 0.92);
            }
            ChibiAnimState::LightSlash(step) => {
                let dir = if step % 2 == 0 { 1.0 } else { -1.0 };
                let s = (t * 9.0).sin();
                p[BoneId::Torso as usize].local_rot = rxyz(0.14, dir * s * 0.52, 0.0);
                p[BoneId::UpperArmR as usize].local_rot = rxyz(-1.15, dir * 0.65, -0.45 * dir);
                p[BoneId::ElbowR as usize].local_rot = rx(-0.48 - s.abs() * 0.35);
                p[BoneId::UpperArmL as usize].local_rot = rx(-0.45);
                p[BoneId::ElbowL as usize].local_rot = rx(-0.78);
                p[BoneId::KneeL as usize].local_rot = rx(0.28);
                p[BoneId::KneeR as usize].local_rot = rx(0.22);
            }
            ChibiAnimState::HeavySlash | ChibiAnimState::Riposte => {
                p[BoneId::Torso as usize].local_rot = rxyz(0.28, -0.42, 0.0);
                p[BoneId::UpperArmR as usize].local_rot = rxyz(-1.45, 0.32, -0.25);
                p[BoneId::ElbowR as usize].local_rot = rx(-0.32);
                p[BoneId::HipL as usize].local_rot = rx(-0.38);
                p[BoneId::KneeL as usize].local_rot = rx(0.55);
                p[BoneId::HipR as usize].local_rot = rx(0.28);
                p[BoneId::KneeR as usize].local_rot = rx(0.20);
            }
            ChibiAnimState::Block | ChibiAnimState::Parry => {
                let parry_kick = if state == ChibiAnimState::Parry {
                    -0.35
                } else {
                    0.0
                };
                p[BoneId::Torso as usize].local_rot = rxyz(0.12, 0.24, 0.0);
                p[BoneId::UpperArmL as usize].local_rot = rxyz(-0.95 + parry_kick, 0.38, 0.22);
                p[BoneId::ElbowL as usize].local_rot = rx(-1.15);
                p[BoneId::UpperArmR as usize].local_rot = rx(-0.55);
                p[BoneId::ElbowR as usize].local_rot = rx(-0.92);
                p[BoneId::KneeL as usize].local_rot = rx(0.32);
                p[BoneId::KneeR as usize].local_rot = rx(0.32);
            }
            ChibiAnimState::CastSkill => {
                p[BoneId::UpperArmL as usize].local_rot = rxyz(-1.25, -0.2, 0.15);
                p[BoneId::ElbowL as usize].local_rot = rx(-0.42);
                p[BoneId::UpperArmR as usize].local_rot = rxyz(-1.35, 0.2, -0.15);
                p[BoneId::ElbowR as usize].local_rot = rx(-0.42);
            }
            ChibiAnimState::DodgeRoll => {
                let spin = t * 14.5;
                p[BoneId::Pelvis as usize].local_rot = rx(spin);
                p[BoneId::ElbowL as usize].local_rot = rx(-1.25);
                p[BoneId::ElbowR as usize].local_rot = rx(-1.25);
                p[BoneId::HipL as usize].local_rot = rx(-1.05);
                p[BoneId::KneeL as usize].local_rot = rx(1.45);
                p[BoneId::HipR as usize].local_rot = rx(-1.05);
                p[BoneId::KneeR as usize].local_rot = rx(1.45);
            }
            ChibiAnimState::HitFlinch => {
                p[BoneId::Torso as usize].local_rot = rx(-0.28);
                p[BoneId::Head as usize].local_rot = rx(-0.18);
                p[BoneId::ElbowL as usize].local_rot = rx(-0.85);
                p[BoneId::ElbowR as usize].local_rot = rx(-0.85);
                p[BoneId::KneeL as usize].local_rot = rx(0.28);
                p[BoneId::KneeR as usize].local_rot = rx(0.28);
            }
            ChibiAnimState::CampfireSeated => {
                p[BoneId::Pelvis as usize].local_pos.y = 0.24;
                p[BoneId::HipL as usize].local_rot = rxyz(-1.28, -0.18, 0.0);
                p[BoneId::KneeL as usize].local_rot = rx(1.32);
                p[BoneId::HipR as usize].local_rot = rxyz(-1.28, 0.18, 0.0);
                p[BoneId::KneeR as usize].local_rot = rx(1.32);
                p[BoneId::ElbowL as usize].local_rot = rx(-0.92);
                p[BoneId::ElbowR as usize].local_rot = rx(-0.92);
            }
            ChibiAnimState::Mounted => {
                p[BoneId::Pelvis as usize].local_pos.y = 0.36;
                p[BoneId::Torso as usize].local_rot = rx(0.10);
                p[BoneId::HipL as usize].local_rot = rxyz(-0.95, 0.0, -0.45);
                p[BoneId::KneeL as usize].local_rot = rx(1.12);
                p[BoneId::HipR as usize].local_rot = rxyz(-0.95, 0.0, 0.45);
                p[BoneId::KneeR as usize].local_rot = rx(1.12);
                p[BoneId::UpperArmL as usize].local_rot = rx(-0.52);
                p[BoneId::ElbowL as usize].local_rot = rx(-0.82);
                p[BoneId::UpperArmR as usize].local_rot = rx(-0.48);
                p[BoneId::ElbowR as usize].local_rot = rx(-0.76);
            }
        }
        p
    }

    pub fn evaluate_pose(&mut self, world_pos: Vec3, yaw: f32, move_speed_norm: f32, dt: f32) {
        self.anim_time += dt;
        self.flash_timer = (self.flash_timer - dt).max(0.0);
        self.blend_t = (self.blend_t + dt * 7.5).min(1.0);

        let cur = Self::sample_pose(self.anim_state, self.anim_time, move_speed_norm);
        let prev = Self::sample_pose(self.prev_state, self.anim_time, move_speed_norm);
        for (i, slot) in self.local_poses.iter_mut().enumerate() {
            *slot = prev[i].lerp(cur[i], self.blend_t);
        }

        // Dynamic cape sway & squash spring.
        let cape_target = 0.14 + move_speed_norm * 0.58 + (self.anim_time * 3.1).sin() * 0.08;
        let cape_pitch = self.cape_spring.update(cape_target, 9.5, dt);
        self.local_poses[BoneId::CapeRoot as usize].local_rot = Quat::from_rotation_x(cape_pitch);

        let sy = self.squash_spring.update(1.0, 14.0, dt).clamp(0.75, 1.28);
        let sxz = 1.0 / sy.sqrt();
        self.local_poses[BoneId::Pelvis as usize].local_scale = Vec3::new(sxz, sy, sxz);

        self.local_poses[BoneId::Root as usize].local_pos = world_pos;
        self.local_poses[BoneId::Root as usize].local_rot = Quat::from_rotation_y(yaw);

        for bone in BoneId::ALL {
            let idx = bone as usize;
            let local = self.local_poses[idx].to_mat4();
            self.world_mats[idx] = match bone.parent() {
                Some(parent) => self.world_mats[parent as usize] * local,
                None => local,
            };
        }
    }

    pub fn trigger_squash(&mut self, factor: f32) {
        self.squash_spring.snap(factor.clamp(0.72, 1.32));
    }

    pub fn local_poses(&self) -> &[BoneTransform; BONE_COUNT] {
        &self.local_poses
    }

    pub fn world_matrices(&self) -> &[Mat4; BONE_COUNT] {
        &self.world_mats
    }

    pub fn socket_matrix(&self, socket: SocketId) -> Mat4 {
        self.world_mats[socket.host_bone() as usize]
    }
}

/// 23-bone articulated chibi Warhorse rig with MidTorso turning flex + Elbow/Knee joints.
#[derive(Clone, Debug)]
pub struct HorseRigState {
    gait_phase: f32,
    mid_torso_yaw: SpringDamper,
    local_poses: [BoneTransform; HORSE_BONE_COUNT],
    world_mats: [Mat4; HORSE_BONE_COUNT],
}

impl Default for HorseRigState {
    fn default() -> Self {
        Self::new()
    }
}

impl HorseRigState {
    pub fn new() -> Self {
        Self {
            gait_phase: 0.0,
            mid_torso_yaw: SpringDamper::new(0.0),
            local_poses: [BoneTransform::identity(); HORSE_BONE_COUNT],
            world_mats: [Mat4::IDENTITY; HORSE_BONE_COUNT],
        }
    }

    fn base_pose() -> [BoneTransform; HORSE_BONE_COUNT] {
        let mut p = [BoneTransform::identity(); HORSE_BONE_COUNT];
        p[HorseBoneId::Pelvis as usize].local_pos = Vec3::new(0.0, 0.92, -0.35);
        p[HorseBoneId::MidTorso as usize].local_pos = Vec3::new(0.0, 0.04, 0.36);
        p[HorseBoneId::Chest as usize].local_pos = Vec3::new(0.0, 0.02, 0.36);
        p[HorseBoneId::Neck1 as usize].local_pos = Vec3::new(0.0, 0.24, 0.30);
        p[HorseBoneId::Neck2 as usize].local_pos = Vec3::new(0.0, 0.28, 0.16);
        p[HorseBoneId::Head as usize].local_pos = Vec3::new(0.0, 0.16, 0.18);
        p[HorseBoneId::ManeRoot as usize].local_pos = Vec3::new(0.0, 0.12, -0.14);
        p[HorseBoneId::Tail1 as usize].local_pos = Vec3::new(0.0, 0.12, -0.34);
        p[HorseBoneId::Tail2 as usize].local_pos = Vec3::new(0.0, -0.26, -0.12);
        p[HorseBoneId::RiderSeat as usize].local_pos = Vec3::new(0.0, 0.38, 0.0);

        p[HorseBoneId::FrontShoulderL as usize].local_pos = Vec3::new(-0.28, -0.10, 0.14);
        p[HorseBoneId::FrontElbowL as usize].local_pos = Vec3::new(0.0, -0.40, 0.0);
        p[HorseBoneId::FrontHoofL as usize].local_pos = Vec3::new(0.0, -0.42, 0.0);

        p[HorseBoneId::FrontShoulderR as usize].local_pos = Vec3::new(0.28, -0.10, 0.14);
        p[HorseBoneId::FrontElbowR as usize].local_pos = Vec3::new(0.0, -0.40, 0.0);
        p[HorseBoneId::FrontHoofR as usize].local_pos = Vec3::new(0.0, -0.42, 0.0);

        p[HorseBoneId::RearHipL as usize].local_pos = Vec3::new(-0.28, -0.06, -0.14);
        p[HorseBoneId::RearKneeL as usize].local_pos = Vec3::new(0.0, -0.42, 0.0);
        p[HorseBoneId::RearHoofL as usize].local_pos = Vec3::new(0.0, -0.44, 0.0);

        p[HorseBoneId::RearHipR as usize].local_pos = Vec3::new(0.28, -0.06, -0.14);
        p[HorseBoneId::RearKneeR as usize].local_pos = Vec3::new(0.0, -0.42, 0.0);
        p[HorseBoneId::RearHoofR as usize].local_pos = Vec3::new(0.0, -0.44, 0.0);
        p
    }

    pub fn evaluate(&mut self, pos: Vec3, yaw: f32, speed: f32, turn_rate: f32, dt: f32) {
        let speed_norm = (speed / 16.0).clamp(0.0, 1.4);
        self.gait_phase += dt * (2.2 + speed_norm * 8.5);
        let mut p = Self::base_pose();

        // Mid-torso spine bends naturally during turning so the mount never looks rigid.
        let target_flex = (turn_rate * 0.24).clamp(-0.34, 0.34);
        let flex_yaw = self.mid_torso_yaw.update(target_flex, 10.0, dt);
        p[HorseBoneId::MidTorso as usize].local_rot =
            Quat::from_euler(EulerRot::YXZ, flex_yaw, 0.0, -flex_yaw * 0.35);
        p[HorseBoneId::Chest as usize].local_rot = Quat::from_rotation_y(flex_yaw * 0.65);

        let bob = (self.gait_phase * 2.0).sin() * 0.06 * speed_norm;
        p[HorseBoneId::Pelvis as usize].local_pos.y += bob;
        p[HorseBoneId::Neck1 as usize].local_rot =
            Quat::from_euler(EulerRot::YXZ, flex_yaw * 0.55, 0.14 + bob * 1.4, 0.0);
        p[HorseBoneId::Neck2 as usize].local_rot =
            Quat::from_euler(EulerRot::YXZ, flex_yaw * 0.45, -0.10 - bob * 0.9, 0.0);

        // Two-segment flowing tail swish.
        let swish = (self.gait_phase * 0.85).sin() * (0.14 + speed_norm * 0.22);
        p[HorseBoneId::Tail1 as usize].local_rot =
            Quat::from_euler(EulerRot::XYZ, 0.24 + speed_norm * 0.25, swish, 0.0);
        p[HorseBoneId::Tail2 as usize].local_rot =
            Quat::from_euler(EulerRot::XYZ, 0.15, swish * 1.25, 0.0);

        // Articulated 4-leg gait with Elbow & Knee bending.
        let amp = (0.12 + speed_norm * 0.58).min(0.75);
        let fl = self.gait_phase.sin() * amp;
        let fr = (self.gait_phase + 0.55).sin() * amp;
        let rl = (self.gait_phase + std::f32::consts::PI).sin() * amp;
        let rr = (self.gait_phase + std::f32::consts::PI + 0.55).sin() * amp;

        p[HorseBoneId::FrontShoulderL as usize].local_rot = Quat::from_rotation_x(fl);
        p[HorseBoneId::FrontElbowL as usize].local_rot = Quat::from_rotation_x(fl.max(0.0) * 1.05);
        p[HorseBoneId::FrontShoulderR as usize].local_rot = Quat::from_rotation_x(fr);
        p[HorseBoneId::FrontElbowR as usize].local_rot = Quat::from_rotation_x(fr.max(0.0) * 1.05);

        p[HorseBoneId::RearHipL as usize].local_rot = Quat::from_rotation_x(rl);
        p[HorseBoneId::RearKneeL as usize].local_rot = Quat::from_rotation_x(-rl.max(0.0) * 1.05);
        p[HorseBoneId::RearHipR as usize].local_rot = Quat::from_rotation_x(rr);
        p[HorseBoneId::RearKneeR as usize].local_rot = Quat::from_rotation_x(-rr.max(0.0) * 1.05);

        p[HorseBoneId::Root as usize].local_pos = pos;
        p[HorseBoneId::Root as usize].local_rot = Quat::from_rotation_y(yaw);

        self.local_poses = p;
        for bone in HorseBoneId::ALL {
            let idx = bone as usize;
            let local = self.local_poses[idx].to_mat4();
            self.world_mats[idx] = match bone.parent() {
                Some(parent) => self.world_mats[parent as usize] * local,
                None => local,
            };
        }
    }

    pub fn local_poses(&self) -> &[BoneTransform; HORSE_BONE_COUNT] {
        &self.local_poses
    }

    pub fn world_matrices(&self) -> &[Mat4; HORSE_BONE_COUNT] {
        &self.world_mats
    }

    pub fn rider_seat_matrix(&self) -> Mat4 {
        self.world_mats[HorseBoneId::RiderSeat as usize]
    }
}

#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct DrakePoseParams {
    pub pos: Vec3,
    pub yaw: f32,
    pub pitch: f32,
    pub bank_roll: f32,
    pub speed: f32,
    pub turn_rate: f32,
    pub airborne: bool,
    pub drakefire_active: bool,
    pub dt: f32,
}

/// 37-bone Sky-Drake rig (MidTorso flex, 3-seg neck+jaw, 5-seg tail, 6-bone wings).
#[derive(Clone, Debug)]
pub struct DrakeRigState {
    anim_time: f32,
    wing_phase: f32,
    mid_torso_yaw: SpringDamper,
    jaw_open: SpringDamper,
    local_poses: [BoneTransform; DRAKE_BONE_COUNT],
    world_mats: [Mat4; DRAKE_BONE_COUNT],
}

impl Default for DrakeRigState {
    fn default() -> Self {
        Self::new()
    }
}

impl DrakeRigState {
    pub fn new() -> Self {
        Self {
            anim_time: 0.0,
            wing_phase: 0.0,
            mid_torso_yaw: SpringDamper::new(0.0),
            jaw_open: SpringDamper::new(0.0),
            local_poses: [BoneTransform::identity(); DRAKE_BONE_COUNT],
            world_mats: [Mat4::IDENTITY; DRAKE_BONE_COUNT],
        }
    }

    fn base_pose() -> [BoneTransform; DRAKE_BONE_COUNT] {
        let mut p = [BoneTransform::identity(); DRAKE_BONE_COUNT];
        p[DrakeBoneId::MidTorso as usize].local_pos = Vec3::new(0.0, 0.06, 0.42);
        p[DrakeBoneId::Chest as usize].local_pos = Vec3::new(0.0, 0.08, 0.46);

        // 3-segment neck + head + jaw.
        p[DrakeBoneId::Neck1 as usize].local_pos = Vec3::new(0.0, 0.22, 0.34);
        p[DrakeBoneId::Neck2 as usize].local_pos = Vec3::new(0.0, 0.26, 0.20);
        p[DrakeBoneId::Neck3 as usize].local_pos = Vec3::new(0.0, 0.24, 0.16);
        p[DrakeBoneId::Head as usize].local_pos = Vec3::new(0.0, 0.12, 0.20);
        p[DrakeBoneId::Jaw as usize].local_pos = Vec3::new(0.0, -0.09, 0.14);

        // 5-segment whip tail.
        p[DrakeBoneId::Tail1 as usize].local_pos = Vec3::new(0.0, 0.02, -0.42);
        p[DrakeBoneId::Tail2 as usize].local_pos = Vec3::new(0.0, -0.02, -0.38);
        p[DrakeBoneId::Tail3 as usize].local_pos = Vec3::new(0.0, -0.01, -0.34);
        p[DrakeBoneId::Tail4 as usize].local_pos = Vec3::new(0.0, 0.03, -0.30);
        p[DrakeBoneId::FlameTip as usize].local_pos = Vec3::new(0.0, 0.08, -0.26);

        // Left wing (6 bones).
        p[DrakeBoneId::WingShoulderL as usize].local_pos = Vec3::new(-0.36, 0.28, 0.08);
        p[DrakeBoneId::WingElbowL as usize].local_pos = Vec3::new(-0.78, 0.16, -0.10);
        p[DrakeBoneId::WingWristL as usize].local_pos = Vec3::new(-0.92, 0.20, 0.08);
        p[DrakeBoneId::WingFinger1L as usize].local_pos = Vec3::new(-0.82, 0.06, -0.12);
        p[DrakeBoneId::WingFinger2L as usize].local_pos = Vec3::new(-0.62, -0.04, -0.44);
        p[DrakeBoneId::WingFinger3L as usize].local_pos = Vec3::new(-0.32, -0.08, -0.62);

        // Right wing (6 bones).
        p[DrakeBoneId::WingShoulderR as usize].local_pos = Vec3::new(0.36, 0.28, 0.08);
        p[DrakeBoneId::WingElbowR as usize].local_pos = Vec3::new(0.78, 0.16, -0.10);
        p[DrakeBoneId::WingWristR as usize].local_pos = Vec3::new(0.92, 0.20, 0.08);
        p[DrakeBoneId::WingFinger1R as usize].local_pos = Vec3::new(0.82, 0.06, -0.12);
        p[DrakeBoneId::WingFinger2R as usize].local_pos = Vec3::new(0.62, -0.04, -0.44);
        p[DrakeBoneId::WingFinger3R as usize].local_pos = Vec3::new(0.32, -0.08, -0.62);

        // 4 articulated legs.
        p[DrakeBoneId::FrontShoulderL as usize].local_pos = Vec3::new(-0.32, -0.12, 0.16);
        p[DrakeBoneId::FrontElbowL as usize].local_pos = Vec3::new(0.0, -0.32, 0.0);
        p[DrakeBoneId::FrontClawL as usize].local_pos = Vec3::new(0.0, -0.32, 0.08);
        p[DrakeBoneId::FrontShoulderR as usize].local_pos = Vec3::new(0.32, -0.12, 0.16);
        p[DrakeBoneId::FrontElbowR as usize].local_pos = Vec3::new(0.0, -0.32, 0.0);
        p[DrakeBoneId::FrontClawR as usize].local_pos = Vec3::new(0.0, -0.32, 0.08);
        p[DrakeBoneId::RearHipL as usize].local_pos = Vec3::new(-0.30, -0.10, -0.14);
        p[DrakeBoneId::RearKneeL as usize].local_pos = Vec3::new(0.0, -0.34, 0.0);
        p[DrakeBoneId::RearClawL as usize].local_pos = Vec3::new(0.0, -0.34, 0.08);
        p[DrakeBoneId::RearHipR as usize].local_pos = Vec3::new(0.30, -0.10, -0.14);
        p[DrakeBoneId::RearKneeR as usize].local_pos = Vec3::new(0.0, -0.34, 0.0);
        p[DrakeBoneId::RearClawR as usize].local_pos = Vec3::new(0.0, -0.34, 0.08);
        p
    }

    pub fn evaluate(&mut self, params: DrakePoseParams) {
        self.anim_time += params.dt;
        let flap_rate = if params.airborne { 5.2 } else { 1.6 };
        self.wing_phase += params.dt * flap_rate;
        let mut p = Self::base_pose();

        // Mid-torso spine flex driven by turn_rate & aerial bank.
        let flex_target = (params.turn_rate * 0.28 + params.bank_roll * 0.35).clamp(-0.42, 0.42);
        let flex_yaw = self.mid_torso_yaw.update(flex_target, 9.0, params.dt);
        p[DrakeBoneId::MidTorso as usize].local_rot =
            Quat::from_euler(EulerRot::YXZ, flex_yaw, 0.0, -params.bank_roll * 0.30);
        p[DrakeBoneId::Chest as usize].local_rot = Quat::from_rotation_y(flex_yaw * 0.6);

        // 3-segment serpentine neck tracking + jaw opening for Drakefire.
        let neck_sway = (self.anim_time * 2.2).sin() * 0.08;
        p[DrakeBoneId::Neck1 as usize].local_rot =
            Quat::from_euler(EulerRot::YXZ, flex_yaw * 0.45 + neck_sway, 0.10, 0.0);
        p[DrakeBoneId::Neck2 as usize].local_rot =
            Quat::from_euler(EulerRot::YXZ, flex_yaw * 0.38 - neck_sway * 0.6, -0.06, 0.0);
        p[DrakeBoneId::Neck3 as usize].local_rot =
            Quat::from_euler(EulerRot::YXZ, flex_yaw * 0.30 + neck_sway * 0.4, -0.08, 0.0);
        let jaw_target = if params.drakefire_active { 0.58 } else { 0.05 };
        let jaw_ang = self.jaw_open.update(jaw_target, 14.0, params.dt);
        p[DrakeBoneId::Jaw as usize].local_rot = Quat::from_rotation_x(jaw_ang);

        // 5-segment traveling-wave whip tail.
        let tail_bones = [
            DrakeBoneId::Tail1,
            DrakeBoneId::Tail2,
            DrakeBoneId::Tail3,
            DrakeBoneId::Tail4,
            DrakeBoneId::FlameTip,
        ];
        for (idx, bone) in tail_bones.iter().enumerate() {
            let phase = self.anim_time * 4.2 - idx as f32 * 0.72;
            let amp = 0.12 + idx as f32 * 0.045;
            let yaw = phase.sin() * amp - flex_yaw * 0.45;
            let pitch = (phase * 0.5).cos() * amp * 0.4;
            p[*bone as usize].local_rot = Quat::from_euler(EulerRot::YXZ, yaw, pitch, 0.0);
        }

        // Multi-segmented wings (shoulder -> elbow -> wrist -> 3 fingers).
        let flap = self.wing_phase.sin();
        let lag = (self.wing_phase - 0.65).sin();
        let wing_amp = if params.airborne { 0.62 } else { 0.16 };
        let fold = if params.airborne { 0.0 } else { 0.52 };

        for (side, bones) in [
            (
                1.0_f32,
                [
                    DrakeBoneId::WingShoulderL,
                    DrakeBoneId::WingElbowL,
                    DrakeBoneId::WingWristL,
                    DrakeBoneId::WingFinger1L,
                    DrakeBoneId::WingFinger2L,
                    DrakeBoneId::WingFinger3L,
                ],
            ),
            (
                -1.0_f32,
                [
                    DrakeBoneId::WingShoulderR,
                    DrakeBoneId::WingElbowR,
                    DrakeBoneId::WingWristR,
                    DrakeBoneId::WingFinger1R,
                    DrakeBoneId::WingFinger2R,
                    DrakeBoneId::WingFinger3R,
                ],
            ),
        ] {
            p[bones[0] as usize].local_rot = Quat::from_euler(
                EulerRot::ZXY,
                side * flap * wing_amp,
                0.0,
                side * fold * 0.4,
            );
            p[bones[1] as usize].local_rot =
                Quat::from_rotation_z(side * (lag * wing_amp * 0.65 + fold * 0.55));
            p[bones[2] as usize].local_rot =
                Quat::from_rotation_z(side * (lag * wing_amp * 0.45 - fold * 0.35));
            p[bones[3] as usize].local_rot = Quat::from_rotation_y(side * (0.12 - fold * 0.25));
            p[bones[4] as usize].local_rot = Quat::from_rotation_y(side * (0.24 - fold * 0.35));
            p[bones[5] as usize].local_rot = Quat::from_rotation_y(side * (0.36 - fold * 0.45));
        }

        // Legs tuck smoothly while airborne, flex in trot on ground.
        if params.airborne {
            for b in [
                DrakeBoneId::FrontShoulderL,
                DrakeBoneId::FrontShoulderR,
                DrakeBoneId::RearHipL,
                DrakeBoneId::RearHipR,
            ] {
                p[b as usize].local_rot = Quat::from_rotation_x(-0.85);
            }
            for b in [
                DrakeBoneId::FrontElbowL,
                DrakeBoneId::FrontElbowR,
                DrakeBoneId::RearKneeL,
                DrakeBoneId::RearKneeR,
            ] {
                p[b as usize].local_rot = Quat::from_rotation_x(1.18);
            }
        } else {
            let s = (self.anim_time * (1.5 + params.speed * 0.5)).sin() * 0.35;
            p[DrakeBoneId::FrontShoulderL as usize].local_rot = Quat::from_rotation_x(s);
            p[DrakeBoneId::FrontElbowL as usize].local_rot =
                Quat::from_rotation_x(s.max(0.0) * 0.8);
            p[DrakeBoneId::FrontShoulderR as usize].local_rot = Quat::from_rotation_x(-s);
            p[DrakeBoneId::FrontElbowR as usize].local_rot =
                Quat::from_rotation_x((-s).max(0.0) * 0.8);
            p[DrakeBoneId::RearHipL as usize].local_rot = Quat::from_rotation_x(-s);
            p[DrakeBoneId::RearKneeL as usize].local_rot =
                Quat::from_rotation_x(-(-s).max(0.0) * 0.8);
            p[DrakeBoneId::RearHipR as usize].local_rot = Quat::from_rotation_x(s);
            p[DrakeBoneId::RearKneeR as usize].local_rot = Quat::from_rotation_x(-s.max(0.0) * 0.8);
        }

        p[DrakeBoneId::Pelvis as usize].local_pos = params.pos;
        p[DrakeBoneId::Pelvis as usize].local_rot =
            Quat::from_euler(EulerRot::YXZ, params.yaw, params.pitch, params.bank_roll);

        self.local_poses = p;
        for bone in DrakeBoneId::ALL {
            let idx = bone as usize;
            let local = self.local_poses[idx].to_mat4();
            self.world_mats[idx] = match bone.parent() {
                Some(parent) => self.world_mats[parent as usize] * local,
                None => local,
            };
        }
    }

    pub fn local_poses(&self) -> &[BoneTransform; DRAKE_BONE_COUNT] {
        &self.local_poses
    }

    pub fn world_matrices(&self) -> &[Mat4; DRAKE_BONE_COUNT] {
        &self.world_mats
    }
}
