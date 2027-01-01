use embercrest_core::config::{
    OAKHAVEN_WORLD_X, OAKHAVEN_WORLD_Z, STRONGHOLD_WORLD_X, STRONGHOLD_WORLD_Z, WATER_LEVEL,
    WORLD_HALF_EXTENT, WORLD_SEED, WORLD_SIZE_METERS,
};
use embercrest_core::math::{
    dist_2d, eval_catmull_rom, fbm_2d, lerp_f, safe_normalize, smooth_step, smoother_step,
    value_noise_2d, ColorRgba,
};
use glam::{Vec2, Vec3};
use serde::{Deserialize, Serialize};

#[repr(u8)]
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq, Hash, Serialize, Deserialize)]
pub enum BiomeId {
    #[default]
    EmeraldValley = 0,
    RiverBasin = 1,
    HighlandForest = 2,
    VolcanicCrags = 3,
}

#[derive(Clone, Copy, Debug, Default, PartialEq, Serialize, Deserialize)]
pub struct TerrainPlateau {
    pub center: Vec2,
    pub inner_radius: f32,
    pub outer_radius: f32,
    pub target_height: f32,
}

#[derive(Clone, Debug, Default, PartialEq, Serialize, Deserialize)]
pub struct RoadSpline {
    pub control_points: Vec<Vec2>,
    pub sampled_points: Vec<Vec2>,
    pub half_width: f32,
    pub cobblestone: bool,
}

#[derive(Clone, Copy, Debug, Default, PartialEq, Serialize, Deserialize)]
pub struct BridgeSite {
    pub pos: Vec3,
    pub yaw: f32,
    pub length: f32,
    pub width: f32,
}

fn sample_catmull_rom_polyline(ctrl: &[Vec2], steps_per_seg: usize) -> Vec<Vec2> {
    let mut out = Vec::new();
    if ctrl.len() < 2 {
        return out;
    }
    for i in 0..(ctrl.len() - 1) {
        let p0 = if i > 0 { ctrl[i - 1] } else { ctrl[i] };
        let p1 = ctrl[i];
        let p2 = ctrl[i + 1];
        let p3 = if i + 2 < ctrl.len() {
            ctrl[i + 2]
        } else {
            ctrl[i + 1]
        };
        for s in 0..steps_per_seg {
            let t = s as f32 / steps_per_seg as f32;
            out.push(eval_catmull_rom(p0, p1, p2, p3, t));
        }
    }
    if let Some(&last) = ctrl.last() {
        out.push(last);
    }
    out
}

fn ridged_fbm_2d(x: f32, z: f32, seed: u32, octaves: i32) -> f32 {
    let mut sum = 0.0;
    let mut amp = 0.5;
    let mut freq = 1.0;
    let mut norm = 0.0;
    for i in 0..octaves {
        let oct_seed = seed.wrapping_add((i * 131) as u32);
        let n = value_noise_2d(x * freq, z * freq, oct_seed);
        let ridge = 1.0 - (n * 2.0 - 1.0).abs();
        sum += ridge * ridge * amp;
        norm += amp;
        amp *= 0.5;
        freq *= 2.05;
    }
    if norm > 0.0 {
        sum / norm
    } else {
        0.0
    }
}

fn min_dist_to_polyline(p: Vec2, poly: &[Vec2]) -> f32 {
    if poly.is_empty() {
        return 99_999.0;
    }
    if poly.len() == 1 {
        return dist_2d(p.x, p.y, poly[0].x, poly[0].y);
    }
    let mut best_sq = f32::MAX;
    for pair in poly.windows(2) {
        let a = pair[0];
        let b = pair[1];
        let ab = b - a;
        let len_sq = ab.length_squared();
        let t = if len_sq > 1e-6 {
            ((p - a).dot(ab) / len_sq).clamp(0.0, 1.0)
        } else {
            0.0
        };
        let q = a + ab * t;
        let d_sq = (p - q).length_squared();
        if d_sq < best_sq {
            best_sq = d_sq;
        }
    }
    best_sq.sqrt()
}

/// Pure-CPU deterministic 4 km x 4 km open world heightfield, biome & river/road system.
#[derive(Clone, Debug)]
pub struct WorldGen {
    seed: u64,
    noise_seed: u32,
    river_samples: Vec<Vec2>,
    plateaus: Vec<TerrainPlateau>,
    roads: Vec<RoadSpline>,
    bridges: Vec<BridgeSite>,
}

impl Default for WorldGen {
    fn default() -> Self {
        Self::new(WORLD_SEED)
    }
}

impl WorldGen {
    pub fn new(seed: u64) -> Self {
        let mut w = Self {
            seed,
            noise_seed: 0x51A7_4D9F,
            river_samples: Vec::new(),
            plateaus: Vec::new(),
            roads: Vec::new(),
            bridges: Vec::new(),
        };
        w.init_layout(seed);
        w
    }

    pub fn init_layout(&mut self, seed: u64) {
        self.seed = seed;
        self.noise_seed = (seed ^ (seed >> 32)) as u32 ^ 0x51A7_4D9F;
        self.plateaus.clear();
        self.roads.clear();
        self.bridges.clear();

        let river_control = [
            Vec2::new(-1850.0, -1100.0),
            Vec2::new(-1150.0, -620.0),
            Vec2::new(-520.0, -160.0),
            Vec2::new(-60.0, 210.0),
            Vec2::new(380.0, 620.0),
            Vec2::new(960.0, 1120.0),
            Vec2::new(1750.0, 1780.0),
        ];
        self.river_samples = sample_catmull_rom_polyline(&river_control, 16);

        // Starter plateau: Oakhaven Ruins (SW emerald valley).
        self.register_plateau(
            Vec2::new(OAKHAVEN_WORLD_X, OAKHAVEN_WORLD_Z),
            28.0,
            70.0,
            2.4,
        );

        // Multi-tiered Ashfang Stronghold crag plateau (NE volcanic crags).
        self.register_plateau(
            Vec2::new(STRONGHOLD_WORLD_X, STRONGHOLD_WORLD_Z),
            125.0,
            240.0,
            18.0,
        );
        self.register_plateau(
            Vec2::new(STRONGHOLD_WORLD_X - 115.0, STRONGHOLD_WORLD_Z + 115.0),
            36.0,
            82.0,
            14.0,
        );
    }

    pub fn register_plateau(
        &mut self,
        center: Vec2,
        inner_radius: f32,
        outer_radius: f32,
        target_height: f32,
    ) {
        self.plateaus.push(TerrainPlateau {
            center,
            inner_radius,
            outer_radius,
            target_height,
        });
    }

    pub fn add_road_spline(&mut self, control_points: Vec<Vec2>, half_width: f32, cobble: bool) {
        if control_points.len() < 2 {
            return;
        }
        let sampled_points = sample_catmull_rom_polyline(&control_points, 12);
        self.roads.push(RoadSpline {
            control_points,
            sampled_points,
            half_width,
            cobblestone: cobble,
        });
    }

    pub fn finalize_layout(&mut self) {
        self.bridges.clear();
        let mut ramp_plateaus = Vec::new();
        for road in &self.roads {
            for pair in road.sampled_points.windows(2) {
                let a = pair[0];
                let b = pair[1];
                let mid = (a + b) * 0.5;
                if self.sample_river_distance(mid.x, mid.y) < 9.0 {
                    let dup = self
                        .bridges
                        .iter()
                        .any(|ex| dist_2d(ex.pos.x, ex.pos.z, mid.x, mid.y) < 75.0);
                    if !dup {
                        let yaw = (b.x - a.x).atan2(b.y - a.y);
                        self.bridges.push(BridgeSite {
                            pos: Vec3::new(mid.x, WATER_LEVEL + 0.1, mid.y),
                            yaw,
                            length: 34.0,
                            width: 9.0,
                        });
                        ramp_plateaus.push((mid, 14.0, 32.0, WATER_LEVEL + 2.0));
                    }
                }
            }
        }
        for (center, inner, outer, target) in ramp_plateaus {
            self.register_plateau(center, inner, outer, target);
        }
    }

    pub fn sample_river_distance(&self, x: f32, z: f32) -> f32 {
        min_dist_to_polyline(Vec2::new(x, z), &self.river_samples)
    }

    /// Returns `(weight, is_cobblestone)`.
    pub fn sample_road_weight(&self, x: f32, z: f32) -> (f32, bool) {
        let mut best = 0.0;
        let mut cobble = false;
        let p = Vec2::new(x, z);
        for road in &self.roads {
            let d = min_dist_to_polyline(p, &road.sampled_points);
            if d < road.half_width + 3.0 {
                let w = 1.0 - smooth_step(road.half_width * 0.55, road.half_width + 3.0, d);
                if w > best {
                    best = w;
                    cobble = road.cobblestone;
                }
            }
        }
        (best, cobble)
    }

    pub fn sample_base_height(&self, x: f32, z: f32) -> f32 {
        let dist_stronghold = dist_2d(x, z, STRONGHOLD_WORLD_X, STRONGHOLD_WORLD_Z);
        let dist_oakhaven = dist_2d(x, z, OAKHAVEN_WORLD_X, OAKHAVEN_WORLD_Z);

        let hills = (fbm_2d(x * 0.0014, z * 0.0014, self.noise_seed, 5) - 0.35) * 28.0;
        let detail =
            (fbm_2d(x * 0.0072, z * 0.0072, self.noise_seed.wrapping_add(77), 3) - 0.5) * 4.2;

        let nw_mask = smooth_step(-400.0, 950.0, -z * 0.7 - x * 0.45);
        let ridges = ridged_fbm_2d(x * 0.0019, z * 0.0019, self.noise_seed.wrapping_add(303), 4);
        let highland_lift = nw_mask * ridges * 38.0;

        let ash_mask = 1.0 - smooth_step(240.0, 880.0, dist_stronghold);
        let ash_peaks = ash_mask * (12.0 + ridges * 46.0);

        let oak_mask = 1.0 - smooth_step(120.0, 520.0, dist_oakhaven);
        let mut h = hills + detail + highland_lift + ash_peaks;
        h = lerp_f(h, 2.2 + detail * 0.35, oak_mask * 0.85);

        let edge_dist = x.abs().max(z.abs());
        if edge_dist > 1680.0 {
            let rim_t = smooth_step(1680.0, WORLD_HALF_EXTENT, edge_dist);
            h += rim_t * (48.0 + ridges * 52.0);
        }

        let r_dist = self.sample_river_distance(x, z);
        if r_dist < 48.0 {
            let carve = 1.0 - smooth_step(10.0, 48.0, r_dist);
            h = lerp_f(h, WATER_LEVEL - 4.2, carve * 0.94);
        }
        h
    }

    pub fn sample_height(&self, x: f32, z: f32) -> f32 {
        let mut h = self.sample_base_height(x, z);

        for p in &self.plateaus {
            let d = dist_2d(x, z, p.center.x, p.center.y);
            if d < p.outer_radius {
                let w = 1.0 - smoother_step(p.inner_radius, p.outer_radius, d);
                h = lerp_f(h, p.target_height, w);
            }
        }

        for b in &self.bridges {
            let d = dist_2d(x, z, b.pos.x, b.pos.z);
            if d < 19.0 {
                let w = 1.0 - smooth_step(9.0, 19.0, d);
                h = h.max(lerp_f(h, WATER_LEVEL + 1.9, w));
            }
        }
        h
    }

    pub fn sample_normal(&self, x: f32, z: f32) -> Vec3 {
        let e = 2.0;
        let h_l = self.sample_height(x - e, z);
        let h_r = self.sample_height(x + e, z);
        let h_d = self.sample_height(x, z - e);
        let h_u = self.sample_height(x, z + e);
        safe_normalize(Vec3::new(h_l - h_r, 2.0 * e, h_d - h_u), Vec3::Y)
    }

    pub fn sample_biome(&self, x: f32, z: f32) -> BiomeId {
        let dist_stronghold = dist_2d(x, z, STRONGHOLD_WORLD_X, STRONGHOLD_WORLD_Z);
        if dist_stronghold < 720.0 {
            return BiomeId::VolcanicCrags;
        }
        if self.sample_river_distance(x, z) < 42.0 {
            return BiomeId::RiverBasin;
        }
        let h = self.sample_height(x, z);
        if h > 19.0 || (-z > 250.0 && x < 550.0) {
            BiomeId::HighlandForest
        } else {
            BiomeId::EmeraldValley
        }
    }

    pub fn sample_biome_color(&self, x: f32, z: f32, height: f32, normal_y: f32) -> ColorRgba {
        let dist_stronghold = dist_2d(x, z, STRONGHOLD_WORLD_X, STRONGHOLD_WORLD_Z);
        let ash_t = 1.0 - smooth_step(340.0, 820.0, dist_stronghold);
        let r_dist = self.sample_river_distance(x, z);
        let sand_t = 1.0 - smooth_step(14.0, 34.0, r_dist);

        let meadow_a = ColorRgba::new(96, 166, 78, 255);
        let meadow_b = ColorRgba::new(128, 184, 92, 255);
        let pine_grass = ColorRgba::new(64, 126, 68, 255);
        let highland_stone = ColorRgba::new(126, 130, 128, 255);
        let river_sand = ColorRgba::new(188, 174, 134, 255);
        let ash_dirt = ColorRgba::new(76, 60, 56, 255);
        let basalt = ColorRgba::new(46, 38, 44, 255);
        let dirt_road = ColorRgba::new(166, 134, 94, 255);
        let cobble_road = ColorRgba::new(148, 142, 134, 255);

        let patch = fbm_2d(x * 0.012, z * 0.012, self.noise_seed.wrapping_add(19), 3);
        let mut c = meadow_a.lerp(meadow_b, patch);

        let high_t = smooth_step(14.0, 34.0, height);
        c = c.lerp(pine_grass, high_t * 0.72);
        let peak_t = smooth_step(38.0, 62.0, height);
        c = c.lerp(highland_stone, peak_t * 0.85);
        c = c.lerp(river_sand, sand_t * 0.85);
        c = c.lerp(ash_dirt.lerp(basalt, patch), ash_t);

        let slope_t = smooth_step(0.18, 0.42, 1.0 - normal_y.clamp(0.0, 1.0));
        c = c.lerp(highland_stone.lerp(basalt, ash_t), slope_t * 0.75);

        let (road_w, cobble) = self.sample_road_weight(x, z);
        if road_w > 0.01 {
            c = c.lerp(if cobble { cobble_road } else { dirt_road }, road_w * 0.92);
        }
        c
    }

    /// Generates a pure-CPU topographic hillshaded RGBA buffer (`size * size * 4` bytes).
    pub fn generate_world_map_rgba(&self, size: usize) -> Vec<u8> {
        let s = size.clamp(64, 512);
        let mut out = vec![0u8; s * s * 4];
        let water_col = ColorRgba::new(52, 128, 188, 255);
        let sun = Vec3::new(-0.45, 0.78, -0.40);
        let denom = (s - 1) as f32;

        for py in 0..s {
            let z = -WORLD_HALF_EXTENT + (py as f32 / denom) * WORLD_SIZE_METERS;
            for px in 0..s {
                let x = -WORLD_HALF_EXTENT + (px as f32 / denom) * WORLD_SIZE_METERS;
                let h = self.sample_height(x, z);
                let col = if h <= WATER_LEVEL + 0.15 {
                    water_col
                } else {
                    let n = self.sample_normal(x, z);
                    let base = self.sample_biome_color(x, z, h, n.y);
                    let shade = (0.75 + n.dot(sun) * 0.42).clamp(0.55, 1.18);
                    base.scale(shade)
                };
                let idx = (py * s + px) * 4;
                out[idx] = col.r;
                out[idx + 1] = col.g;
                out[idx + 2] = col.b;
                out[idx + 3] = col.a;
            }
        }
        out
    }

    pub fn river_samples(&self) -> &[Vec2] {
        &self.river_samples
    }

    pub fn roads(&self) -> &[RoadSpline] {
        &self.roads
    }

    pub fn bridges(&self) -> &[BridgeSite] {
        &self.bridges
    }

    pub fn plateaus(&self) -> &[TerrainPlateau] {
        &self.plateaus
    }

    pub fn seed(&self) -> u64 {
        self.seed
    }
}
