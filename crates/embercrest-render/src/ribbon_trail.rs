use std::collections::VecDeque;

use embercrest_core::math::ColorRgba;
use glam::Vec3;

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct RibbonSample {
    pub tip: Vec3,
    pub base: Vec3,
    pub age: f32,
    pub lifetime: f32,
    pub core_color: ColorRgba,
    pub edge_color: ColorRgba,
}

#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct HermiteStripVertex {
    pub tip: Vec3,
    pub base: Vec3,
    pub u: f32,
    pub core_color: ColorRgba,
    pub edge_color: ColorRgba,
}

/// Smooth cubic Hermite-interpolated 3D glowing weapon slash ribbon trail.
#[derive(Clone, Debug)]
pub struct RibbonTrail {
    max_samples: usize,
    samples: VecDeque<RibbonSample>,
}

impl Default for RibbonTrail {
    fn default() -> Self {
        Self::new(20)
    }
}

impl RibbonTrail {
    pub fn new(max_samples: usize) -> Self {
        Self {
            max_samples: max_samples.max(2),
            samples: VecDeque::new(),
        }
    }

    pub fn emit(
        &mut self,
        tip: Vec3,
        base: Vec3,
        core_color: ColorRgba,
        edge_color: ColorRgba,
        lifetime: f32,
    ) {
        self.samples.push_back(RibbonSample {
            tip,
            base,
            age: 0.0,
            lifetime: lifetime.max(0.05),
            core_color,
            edge_color,
        });
        while self.samples.len() > self.max_samples {
            self.samples.pop_front();
        }
    }

    pub fn update(&mut self, dt: f32) {
        for s in &mut self.samples {
            s.age += dt;
        }
        self.samples.retain(|s| s.age < s.lifetime);
    }

    pub fn clear(&mut self) {
        self.samples.clear();
    }

    pub fn is_empty(&self) -> bool {
        self.samples.len() < 2
    }

    pub fn sample_count(&self) -> usize {
        self.samples.len()
    }

    fn eval_hermite(p0: Vec3, m0: Vec3, p1: Vec3, m1: Vec3, t: f32) -> Vec3 {
        let t2 = t * t;
        let t3 = t2 * t;
        let h00 = 2.0 * t3 - 3.0 * t2 + 1.0;
        let h10 = t3 - 2.0 * t2 + t;
        let h01 = -2.0 * t3 + 3.0 * t2;
        let h11 = t3 - t2;
        p0 * h00 + m0 * h10 + p1 * h01 + m1 * h11
    }

    /// Evaluates a smooth strip with `(sample_count - 1) * subdivisions + 1` vertices.
    pub fn generate_hermite_strip(&self, subdivisions: usize) -> Vec<HermiteStripVertex> {
        let n = self.samples.len();
        if n < 2 {
            return Vec::new();
        }
        let subs = subdivisions.max(1);
        let mut out = Vec::with_capacity((n - 1) * subs + 1);

        let tip_tan = |i: usize| -> Vec3 {
            let prev = self.samples[i.saturating_sub(1)].tip;
            let next = self.samples[(i + 1).min(n - 1)].tip;
            (next - prev) * 0.5
        };
        let base_tan = |i: usize| -> Vec3 {
            let prev = self.samples[i.saturating_sub(1)].base;
            let next = self.samples[(i + 1).min(n - 1)].base;
            (next - prev) * 0.5
        };

        for i in 0..(n - 1) {
            let s0 = &self.samples[i];
            let s1 = &self.samples[i + 1];
            let mt0 = tip_tan(i);
            let mt1 = tip_tan(i + 1);
            let mb0 = base_tan(i);
            let mb1 = base_tan(i + 1);

            for sub in 0..subs {
                let t = sub as f32 / subs as f32;
                let u = (i as f32 + t) / (n - 1) as f32;
                let fade = (1.0 - (s0.age + (s1.age - s0.age) * t) / s0.lifetime).clamp(0.0, 1.0);
                let mut core = s0.core_color.lerp(s1.core_color, t);
                let mut edge = s0.edge_color.lerp(s1.edge_color, t);
                core.a = (core.a as f32 * fade) as u8;
                edge.a = (edge.a as f32 * fade) as u8;
                out.push(HermiteStripVertex {
                    tip: Self::eval_hermite(s0.tip, mt0, s1.tip, mt1, t),
                    base: Self::eval_hermite(s0.base, mb0, s1.base, mb1, t),
                    u,
                    core_color: core,
                    edge_color: edge,
                });
            }
        }
        let last = &self.samples[n - 1];
        let fade = (1.0 - last.age / last.lifetime).clamp(0.0, 1.0);
        let mut core = last.core_color;
        let mut edge = last.edge_color;
        core.a = (core.a as f32 * fade) as u8;
        edge.a = (edge.a as f32 * fade) as u8;
        out.push(HermiteStripVertex {
            tip: last.tip,
            base: last.base,
            u: 1.0,
            core_color: core,
            edge_color: edge,
        });
        out
    }
}
