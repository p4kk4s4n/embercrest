use std::f32::consts::{PI, TAU};

use glam::{Mat4, Quat, Vec2, Vec3};
use serde::{Deserialize, Serialize};

pub const DEG2RAD: f32 = PI / 180.0;
pub const RAD2DEG: f32 = 180.0 / PI;

#[derive(Clone, Copy, Debug, Default, PartialEq, Eq, Hash, Serialize, Deserialize)]
pub struct ColorRgba {
    pub r: u8,
    pub g: u8,
    pub b: u8,
    pub a: u8,
}

impl ColorRgba {
    pub const fn new(r: u8, g: u8, b: u8, a: u8) -> Self {
        Self { r, g, b, a }
    }

    pub fn scale(self, factor: f32) -> Self {
        Self {
            r: (self.r as f32 * factor).clamp(0.0, 255.0) as u8,
            g: (self.g as f32 * factor).clamp(0.0, 255.0) as u8,
            b: (self.b as f32 * factor).clamp(0.0, 255.0) as u8,
            a: self.a,
        }
    }

    pub fn lerp(self, other: Self, t: f32) -> Self {
        let u = t.clamp(0.0, 1.0);
        Self {
            r: lerp_f(self.r as f32, other.r as f32, u) as u8,
            g: lerp_f(self.g as f32, other.g as f32, u) as u8,
            b: lerp_f(self.b as f32, other.b as f32, u) as u8,
            a: lerp_f(self.a as f32, other.a as f32, u) as u8,
        }
    }
}

pub fn clamp_f(v: f32, lo: f32, hi: f32) -> f32 {
    v.clamp(lo, hi)
}

pub fn lerp_f(a: f32, b: f32, t: f32) -> f32 {
    a + (b - a) * t
}

pub fn smooth_step(edge0: f32, edge1: f32, x: f32) -> f32 {
    let t = ((x - edge0) / (edge1 - edge0)).clamp(0.0, 1.0);
    t * t * (3.0 - 2.0 * t)
}

pub fn smoother_step(edge0: f32, edge1: f32, x: f32) -> f32 {
    let t = ((x - edge0) / (edge1 - edge0)).clamp(0.0, 1.0);
    t * t * t * (t * (t * 6.0 - 15.0) + 10.0)
}

pub fn exp_decay(current: f32, target: f32, decay: f32, dt: f32) -> f32 {
    target + (current - target) * (-decay * dt).exp()
}

pub fn wrap_angle(mut angle_rad: f32) -> f32 {
    while angle_rad > PI {
        angle_rad -= TAU;
    }
    while angle_rad < -PI {
        angle_rad += TAU;
    }
    angle_rad
}

pub fn lerp_angle(a: f32, b: f32, t: f32) -> f32 {
    a + wrap_angle(b - a) * t
}

pub fn dist_2d(ax: f32, az: f32, bx: f32, bz: f32) -> f32 {
    let dx = bx - ax;
    let dz = bz - az;
    (dx * dx + dz * dz).sqrt()
}

pub fn safe_normalize(v: Vec3, fallback: Vec3) -> Vec3 {
    let len_sq = v.length_squared();
    if len_sq < 1e-10 {
        fallback
    } else {
        v / len_sq.sqrt()
    }
}

pub fn mul_add(a: Vec3, b: Vec3, scale: f32) -> Vec3 {
    a + b * scale
}

pub fn mat4_from_trs(pos: Vec3, euler_rad: Vec3, scale: Vec3) -> Mat4 {
    let rot = Quat::from_euler(glam::EulerRot::XYZ, euler_rad.x, euler_rad.y, euler_rad.z);
    Mat4::from_scale_rotation_translation(scale, rot, pos)
}

pub fn mat4_from_pos_yaw_scale(pos: Vec3, yaw_rad: f32, scale: Vec3) -> Mat4 {
    Mat4::from_scale_rotation_translation(scale, Quat::from_rotation_y(yaw_rad), pos)
}

pub fn mat4_from_pos_quat_scale(pos: Vec3, rot: Quat, scale: Vec3) -> Mat4 {
    Mat4::from_scale_rotation_translation(scale, rot.normalize(), pos)
}

pub fn quat_from_axis_angle(axis: Vec3, angle_rad: f32) -> Quat {
    Quat::from_axis_angle(safe_normalize(axis, Vec3::Y), angle_rad)
}

pub fn quat_look_rotation_y(yaw_rad: f32) -> Quat {
    Quat::from_rotation_y(yaw_rad)
}

pub fn quat_slerp(a: Quat, b: Quat, t: f32) -> Quat {
    a.slerp(b, t.clamp(0.0, 1.0))
}

#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct SpringDamper {
    pub value: f32,
    pub velocity: f32,
}

impl SpringDamper {
    pub const fn new(value: f32) -> Self {
        Self {
            value,
            velocity: 0.0,
        }
    }

    pub fn update(&mut self, target: f32, omega: f32, dt: f32) -> f32 {
        let x = self.value - target;
        let exp_term = (-omega * dt).exp();
        let temp = (self.velocity + omega * x) * dt;
        self.velocity = (self.velocity - omega * temp) * exp_term;
        self.value = target + (x + temp) * exp_term;
        self.value
    }

    pub fn snap(&mut self, v: f32) {
        self.value = v;
        self.velocity = 0.0;
    }
}

#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct SpringDamper3 {
    pub x: SpringDamper,
    pub y: SpringDamper,
    pub z: SpringDamper,
}

impl SpringDamper3 {
    pub const fn new(value: Vec3) -> Self {
        Self {
            x: SpringDamper::new(value.x),
            y: SpringDamper::new(value.y),
            z: SpringDamper::new(value.z),
        }
    }

    pub fn update(&mut self, target: Vec3, omega: f32, dt: f32) -> Vec3 {
        Vec3::new(
            self.x.update(target.x, omega, dt),
            self.y.update(target.y, omega, dt),
            self.z.update(target.z, omega, dt),
        )
    }

    pub fn value(&self) -> Vec3 {
        Vec3::new(self.x.value, self.y.value, self.z.value)
    }

    pub fn snap(&mut self, v: Vec3) {
        self.x.snap(v.x);
        self.y.snap(v.y);
        self.z.snap(v.z);
    }
}

pub fn eval_catmull_rom(p0: Vec2, p1: Vec2, p2: Vec2, p3: Vec2, t: f32) -> Vec2 {
    let t2 = t * t;
    let t3 = t2 * t;
    0.5 * ((2.0 * p1)
        + (-p0 + p2) * t
        + (2.0 * p0 - 5.0 * p1 + 4.0 * p2 - p3) * t2
        + (-p0 + 3.0 * p1 - 3.0 * p2 + p3) * t3)
}

pub fn eval_catmull_rom_tangent(p0: Vec2, p1: Vec2, p2: Vec2, p3: Vec2, t: f32) -> Vec2 {
    let t2 = t * t;
    0.5 * ((-p0 + p2)
        + 2.0 * (2.0 * p0 - 5.0 * p1 + 4.0 * p2 - p3) * t
        + 3.0 * (-p0 + 3.0 * p1 - 3.0 * p2 + p3) * t2)
}

pub fn eval_cubic_bezier(p0: Vec3, p1: Vec3, p2: Vec3, p3: Vec3, t: f32) -> Vec3 {
    let u = 1.0 - t;
    let b0 = u * u * u;
    let b1 = 3.0 * u * u * t;
    let b2 = 3.0 * u * t * t;
    let b3 = t * t * t;
    p0 * b0 + p1 * b1 + p2 * b2 + p3 * b3
}

pub fn eval_cubic_bezier_deriv(p0: Vec3, p1: Vec3, p2: Vec3, p3: Vec3, t: f32) -> Vec3 {
    let u = 1.0 - t;
    let d0 = 3.0 * u * u;
    let d1 = 6.0 * u * t;
    let d2 = 3.0 * t * t;
    (p1 - p0) * d0 + (p2 - p1) * d1 + (p3 - p2) * d2
}

pub fn eval_bicubic_bezier_patch(ctrl: &[[Vec3; 4]; 4], u: f32, v: f32) -> Vec3 {
    let rows = [
        eval_cubic_bezier(ctrl[0][0], ctrl[0][1], ctrl[0][2], ctrl[0][3], v),
        eval_cubic_bezier(ctrl[1][0], ctrl[1][1], ctrl[1][2], ctrl[1][3], v),
        eval_cubic_bezier(ctrl[2][0], ctrl[2][1], ctrl[2][2], ctrl[2][3], v),
        eval_cubic_bezier(ctrl[3][0], ctrl[3][1], ctrl[3][2], ctrl[3][3], v),
    ];
    eval_cubic_bezier(rows[0], rows[1], rows[2], rows[3], u)
}

pub fn eval_bicubic_bezier_normal(ctrl: &[[Vec3; 4]; 4], u: f32, v: f32) -> Vec3 {
    let mut rows = [Vec3::ZERO; 4];
    let mut d_rows_dv = [Vec3::ZERO; 4];
    for i in 0..4 {
        rows[i] = eval_cubic_bezier(ctrl[i][0], ctrl[i][1], ctrl[i][2], ctrl[i][3], v);
        d_rows_dv[i] = eval_cubic_bezier_deriv(ctrl[i][0], ctrl[i][1], ctrl[i][2], ctrl[i][3], v);
    }
    let dp_du = eval_cubic_bezier_deriv(rows[0], rows[1], rows[2], rows[3], u);
    let dp_dv = eval_cubic_bezier(d_rows_dv[0], d_rows_dv[1], d_rows_dv[2], d_rows_dv[3], u);
    safe_normalize(dp_du.cross(dp_dv), Vec3::Z)
}

fn split_mix32(state: &mut u32) -> u32 {
    *state = state.wrapping_add(0x9E37_79B9);
    let mut z = *state;
    z = (z ^ (z >> 16)).wrapping_mul(0x85EB_CA6B);
    z = (z ^ (z >> 13)).wrapping_mul(0xC2B2_AE35);
    z ^ (z >> 16)
}

/// Deterministic seeded PRNG (xoshiro128++).
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct Rng {
    s: [u32; 4],
}

impl Default for Rng {
    fn default() -> Self {
        Self::new(0x1234_5678_9ABC_DEF0)
    }
}

impl Rng {
    pub fn new(seed: u64) -> Self {
        let mut rng = Self { s: [1, 2, 3, 4] };
        rng.seed(seed);
        rng
    }

    pub fn seed(&mut self, seed: u64) {
        let mut s = (seed ^ (seed >> 32)) as u32;
        if s == 0 {
            s = 0xA3C5_9AC3;
        }
        self.s[0] = split_mix32(&mut s);
        self.s[1] = split_mix32(&mut s);
        self.s[2] = split_mix32(&mut s);
        self.s[3] = split_mix32(&mut s);
        if (self.s[0] | self.s[1] | self.s[2] | self.s[3]) == 0 {
            self.s[0] = 1;
        }
    }

    pub fn next_u32(&mut self) -> u32 {
        let result = self.s[0]
            .wrapping_add(self.s[3])
            .rotate_left(7)
            .wrapping_add(self.s[0]);
        let t = self.s[1] << 9;
        self.s[2] ^= self.s[0];
        self.s[3] ^= self.s[1];
        self.s[1] ^= self.s[2];
        self.s[0] ^= self.s[3];
        self.s[2] ^= t;
        self.s[3] = self.s[3].rotate_left(11);
        result
    }

    pub fn float01(&mut self) -> f32 {
        (self.next_u32() >> 8) as f32 * (1.0 / 16_777_216.0)
    }

    pub fn range(&mut self, min_val: f32, max_val: f32) -> f32 {
        min_val + (max_val - min_val) * self.float01()
    }

    pub fn range_int(&mut self, min_inclusive: i32, max_inclusive: i32) -> i32 {
        if max_inclusive <= min_inclusive {
            return min_inclusive;
        }
        let span = (max_inclusive - min_inclusive) as u32 + 1;
        min_inclusive + (self.next_u32() % span) as i32
    }

    pub fn chance(&mut self, probability: f32) -> bool {
        self.float01() < probability
    }
}

pub fn hash_2d(ix: i32, iz: i32, seed: u32) -> u32 {
    let mut h = (ix as u32)
        .wrapping_mul(374_761_393)
        .wrapping_add((iz as u32).wrapping_mul(668_265_263))
        .wrapping_add(seed.wrapping_mul(2_147_483_647));
    h = (h ^ (h >> 13)).wrapping_mul(1_274_126_177);
    h ^ (h >> 16)
}

pub fn value_noise_2d(x: f32, z: f32, seed: u32) -> f32 {
    let ix = x.floor() as i32;
    let iz = z.floor() as i32;
    let fx = x - ix as f32;
    let fz = z - iz as f32;
    let u = fx * fx * (3.0 - 2.0 * fx);
    let v = fz * fz * (3.0 - 2.0 * fz);

    let corner = |cx: i32, cz: i32| (hash_2d(cx, cz, seed) & 0xFFFF) as f32 / 65_535.0;

    let a = corner(ix, iz);
    let b = corner(ix + 1, iz);
    let c = corner(ix, iz + 1);
    let d = corner(ix + 1, iz + 1);
    lerp_f(lerp_f(a, b, u), lerp_f(c, d, u), v)
}

pub fn fbm_2d(x: f32, z: f32, seed: u32, octaves: i32) -> f32 {
    let mut sum = 0.0;
    let mut amp = 0.5;
    let mut freq = 1.0;
    let mut norm = 0.0;
    for i in 0..octaves {
        let octave_seed = seed.wrapping_add((i * 97) as u32);
        sum += value_noise_2d(x * freq, z * freq, octave_seed) * amp;
        norm += amp;
        amp *= 0.5;
        freq *= 2.02;
    }
    if norm > 0.0 {
        sum / norm
    } else {
        0.0
    }
}

pub fn ray_intersect_sphere(
    origin: Vec3,
    unit_dir: Vec3,
    center: Vec3,
    radius: f32,
    max_dist: f32,
) -> Option<f32> {
    let oc = origin - center;
    let b = oc.dot(unit_dir);
    let c = oc.dot(oc) - radius * radius;
    let disc = b * b - c;
    if disc < 0.0 {
        return None;
    }
    let t = -b - disc.sqrt();
    if (0.0..=max_dist).contains(&t) {
        Some(t)
    } else {
        None
    }
}

pub fn ray_intersect_aabb(
    origin: Vec3,
    unit_dir: Vec3,
    box_min: Vec3,
    box_max: Vec3,
    max_dist: f32,
) -> Option<f32> {
    let mut tmin = 0.0_f32;
    let mut tmax = max_dist;

    let mut slab = |o: f32, d: f32, mn: f32, mx: f32| -> bool {
        if d.abs() < 1e-6 {
            return o >= mn && o <= mx;
        }
        let inv = 1.0 / d;
        let mut t1 = (mn - o) * inv;
        let mut t2 = (mx - o) * inv;
        if t1 > t2 {
            std::mem::swap(&mut t1, &mut t2);
        }
        tmin = tmin.max(t1);
        tmax = tmax.min(t2);
        tmin <= tmax
    };

    if !slab(origin.x, unit_dir.x, box_min.x, box_max.x) {
        return None;
    }
    if !slab(origin.y, unit_dir.y, box_min.y, box_max.y) {
        return None;
    }
    if !slab(origin.z, unit_dir.z, box_min.z, box_max.z) {
        return None;
    }

    Some(tmin)
}
