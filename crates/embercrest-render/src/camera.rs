use std::f32::consts::PI;

use embercrest_core::config::{
    CAMERA_DEFAULT_DIST, CAMERA_FOV_DEG, CAMERA_GROUND_CLEAR, CAMERA_MAX_DIST, CAMERA_MIN_DIST,
    CAMERA_PIVOT_Y, CAMERA_SHOULDER_X,
};
use embercrest_core::math::{
    ray_intersect_aabb, ray_intersect_sphere, safe_normalize, wrap_angle, SpringDamper,
    SpringDamper3,
};
use embercrest_core::types::ColliderAabb;
use glam::{Mat4, Vec3};

#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct ColliderSphere {
    pub center: Vec3,
    pub radius: f32,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct CameraState {
    pub position: Vec3,
    pub target: Vec3,
    pub up: Vec3,
    pub fov_deg: f32,
}

impl Default for CameraState {
    fn default() -> Self {
        Self {
            position: Vec3::new(0.0, 4.0, 8.0),
            target: Vec3::new(0.0, CAMERA_PIVOT_Y, 0.0),
            up: Vec3::Y,
            fov_deg: CAMERA_FOV_DEG,
        }
    }
}

impl CameraState {
    pub fn view_matrix(&self) -> Mat4 {
        Mat4::look_at_rh(self.position, self.target, self.up)
    }

    pub fn proj_matrix(&self, aspect: f32, near: f32, far: f32) -> Mat4 {
        Mat4::perspective_rh(self.fov_deg.to_radians(), aspect.max(0.1), near, far)
    }

    pub fn view_proj(&self, aspect: f32, near: f32, far: f32) -> Mat4 {
        self.proj_matrix(aspect, near, far) * self.view_matrix()
    }
}

/// Critically damped over-the-shoulder 3rd-person orbit camera with raycast pull-in.
#[derive(Clone, Debug)]
pub struct CameraRig {
    camera: CameraState,
    yaw: f32,
    pitch: f32,
    desired_dist: f32,
    shoulder_x: f32,
    pivot_spring: SpringDamper3,
    current_dist: SpringDamper,
}

impl Default for CameraRig {
    fn default() -> Self {
        Self::new()
    }
}

impl CameraRig {
    pub fn new() -> Self {
        Self {
            camera: CameraState::default(),
            yaw: PI,
            pitch: 0.32,
            desired_dist: CAMERA_DEFAULT_DIST,
            shoulder_x: CAMERA_SHOULDER_X,
            pivot_spring: SpringDamper3::new(Vec3::ZERO),
            current_dist: SpringDamper::new(CAMERA_DEFAULT_DIST),
        }
    }

    pub fn snap_to(&mut self, target_world_pos: Vec3) {
        let pivot = Vec3::new(
            target_world_pos.x,
            target_world_pos.y + CAMERA_PIVOT_Y,
            target_world_pos.z,
        );
        self.pivot_spring.snap(pivot);
        self.current_dist.snap(self.desired_dist);
    }

    pub fn add_orbit_input(&mut self, delta_yaw: f32, delta_pitch: f32, zoom_delta: f32) {
        self.yaw = wrap_angle(self.yaw + delta_yaw);
        self.pitch = (self.pitch + delta_pitch).clamp(-0.18, 1.15);
        self.desired_dist =
            (self.desired_dist + zoom_delta).clamp(CAMERA_MIN_DIST, CAMERA_MAX_DIST);
    }

    pub fn compute_safe_arm_distance<F>(
        &self,
        pivot: Vec3,
        dir_to_camera: Vec3,
        desired_dist: f32,
        terrain_height: Option<&F>,
        spheres: &[ColliderSphere],
        boxes: &[ColliderAabb],
    ) -> f32
    where
        F: Fn(f32, f32) -> f32,
    {
        let unit_dir = safe_normalize(dir_to_camera, -Vec3::Z);
        let mut safe_dist = desired_dist;
        let hit_pad = 0.42;

        for s in spheres {
            if let Some(hit_t) =
                ray_intersect_sphere(pivot, unit_dir, s.center, s.radius, safe_dist)
            {
                safe_dist = safe_dist.min((hit_t - hit_pad).max(1.2));
            }
        }
        for b in boxes {
            if let Some(hit_t) = ray_intersect_aabb(pivot, unit_dir, b.min, b.max, safe_dist) {
                safe_dist = safe_dist.min((hit_t - hit_pad).max(1.2));
            }
        }
        if let Some(height_fn) = terrain_height {
            let steps = 16;
            for i in 1..=steps {
                let t = (i as f32 / steps as f32) * safe_dist;
                let sample = pivot + unit_dir * t;
                let ground_y = height_fn(sample.x, sample.z) + CAMERA_GROUND_CLEAR;
                if sample.y < ground_y {
                    safe_dist = safe_dist.min((t - 0.35).max(1.2));
                    break;
                }
            }
        }
        safe_dist
    }

    pub fn update<F>(
        &mut self,
        target_world_pos: Vec3,
        terrain_height: Option<&F>,
        spheres: &[ColliderSphere],
        boxes: &[ColliderAabb],
        dt: f32,
    ) where
        F: Fn(f32, f32) -> f32,
    {
        let fwd_xz = Vec3::new(self.yaw.sin(), 0.0, self.yaw.cos());
        let right_xz = Vec3::new(-fwd_xz.z, 0.0, fwd_xz.x);

        let desired_pivot = Vec3::new(
            target_world_pos.x + right_xz.x * self.shoulder_x,
            target_world_pos.y + CAMERA_PIVOT_Y,
            target_world_pos.z + right_xz.z * self.shoulder_x,
        );
        let pivot = self.pivot_spring.update(desired_pivot, 13.0, dt);

        let horiz = self.pitch.cos();
        let vert = self.pitch.sin();
        let arm_dir = safe_normalize(
            Vec3::new(-self.yaw.sin() * horiz, vert, -self.yaw.cos() * horiz),
            -Vec3::Z,
        );
        let safe_dist = self.compute_safe_arm_distance(
            pivot,
            arm_dir,
            self.desired_dist,
            terrain_height,
            spheres,
            boxes,
        );
        let omega = if safe_dist < self.current_dist.value {
            26.0
        } else {
            10.0
        };
        let smooth_dist = self.current_dist.update(safe_dist, omega, dt);

        let mut cam_pos = pivot + arm_dir * smooth_dist;
        if let Some(height_fn) = terrain_height {
            let min_ground = height_fn(cam_pos.x, cam_pos.z) + CAMERA_GROUND_CLEAR;
            if cam_pos.y < min_ground {
                cam_pos.y = min_ground;
            }
        }

        self.camera.target = pivot;
        self.camera.position = cam_pos;
        self.camera.fov_deg = CAMERA_FOV_DEG;
    }

    pub fn camera(&self) -> &CameraState {
        &self.camera
    }

    pub fn yaw(&self) -> f32 {
        self.yaw
    }

    pub fn pitch(&self) -> f32 {
        self.pitch
    }

    pub fn desired_dist(&self) -> f32 {
        self.desired_dist
    }

    pub fn current_dist(&self) -> f32 {
        self.current_dist.value
    }
}
