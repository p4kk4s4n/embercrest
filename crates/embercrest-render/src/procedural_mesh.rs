use std::collections::HashMap;
use std::f32::consts::{FRAC_PI_2, PI, TAU};

use bytemuck::{Pod, Zeroable};
use embercrest_core::math::{
    eval_bicubic_bezier_normal, eval_bicubic_bezier_patch, eval_catmull_rom,
    eval_catmull_rom_tangent, safe_normalize, ColorRgba,
};
use glam::{Mat4, Vec2, Vec3};
use serde::{Deserialize, Serialize};

/// Per-vertex / per-submesh PBR-style parameters for the Cel-PBR shader.
#[derive(Clone, Copy, Debug, PartialEq, Serialize, Deserialize)]
pub struct MaterialSpec {
    pub metallic: f32,
    pub roughness: f32,
    pub emissive: f32,
}

impl Default for MaterialSpec {
    fn default() -> Self {
        Self {
            metallic: 0.08,
            roughness: 0.56,
            emissive: 0.0,
        }
    }
}

pub const MAT_SKIN: MaterialSpec = MaterialSpec {
    metallic: 0.02,
    roughness: 0.62,
    emissive: 0.0,
};
pub const MAT_CLOTH: MaterialSpec = MaterialSpec {
    metallic: 0.0,
    roughness: 0.80,
    emissive: 0.0,
};
pub const MAT_WOOD: MaterialSpec = MaterialSpec {
    metallic: 0.03,
    roughness: 0.72,
    emissive: 0.0,
};
pub const MAT_STONE: MaterialSpec = MaterialSpec {
    metallic: 0.04,
    roughness: 0.84,
    emissive: 0.0,
};
pub const MAT_STEEL: MaterialSpec = MaterialSpec {
    metallic: 0.88,
    roughness: 0.22,
    emissive: 0.0,
};
pub const MAT_GOLD: MaterialSpec = MaterialSpec {
    metallic: 0.92,
    roughness: 0.24,
    emissive: 0.0,
};
pub const MAT_GLASS: MaterialSpec = MaterialSpec {
    metallic: 0.15,
    roughness: 0.12,
    emissive: 0.08,
};
pub const MAT_FOLIAGE: MaterialSpec = MaterialSpec {
    metallic: 0.0,
    roughness: 0.85,
    emissive: 0.0,
};

#[derive(Clone, Debug, Default, PartialEq, Serialize, Deserialize)]
pub struct SubMeshTag {
    pub name: String,
    pub index_start: u32,
    pub index_count: u32,
    pub material: MaterialSpec,
}

/// Interleaved GPU vertex layout consumed by Cel-PBR, outline, and shadow shaders.
#[repr(C)]
#[derive(Clone, Copy, Debug, Default, PartialEq, Pod, Zeroable)]
pub struct GpuVertex {
    pub position: [f32; 3],
    pub normal: [f32; 3],
    pub uv: [f32; 2],
    pub mat_params: [f32; 2],
    pub color: [f32; 4],
}

impl GpuVertex {
    pub const ATTRS: [wgpu::VertexAttribute; 5] = wgpu::vertex_attr_array![
        0 => Float32x3,
        1 => Float32x3,
        2 => Float32x2,
        3 => Float32x2,
        4 => Float32x4,
    ];

    pub const fn layout() -> wgpu::VertexBufferLayout<'static> {
        wgpu::VertexBufferLayout {
            array_stride: std::mem::size_of::<GpuVertex>() as wgpu::BufferAddress,
            step_mode: wgpu::VertexStepMode::Vertex,
            attributes: &Self::ATTRS,
        }
    }
}

/// Pure-CPU procedural mesh buffer (headless-safe for geometry validation & combining).
#[derive(Clone, Debug, Default, PartialEq)]
pub struct MeshData {
    pub positions: Vec<Vec3>,
    pub normals: Vec<Vec3>,
    pub uvs: Vec<Vec2>,
    pub mat_params: Vec<Vec2>,
    pub colors: Vec<ColorRgba>,
    pub indices: Vec<u32>,
    pub sub_meshes: Vec<SubMeshTag>,
}

impl MeshData {
    pub fn new() -> Self {
        Self::default()
    }

    pub fn clear(&mut self) {
        self.positions.clear();
        self.normals.clear();
        self.uvs.clear();
        self.mat_params.clear();
        self.colors.clear();
        self.indices.clear();
        self.sub_meshes.clear();
    }

    pub fn is_empty(&self) -> bool {
        self.positions.is_empty() || self.indices.is_empty()
    }

    pub fn triangle_count(&self) -> usize {
        self.indices.len() / 3
    }

    pub fn apply_material(&mut self, spec: MaterialSpec) {
        let p = Vec2::new(spec.metallic, spec.roughness);
        for m in &mut self.mat_params {
            *m = p;
        }
        for sm in &mut self.sub_meshes {
            sm.material = spec;
        }
    }

    pub fn append(
        &mut self,
        other: &MeshData,
        transform: Mat4,
        tag_name: &str,
        override_mat: Option<MaterialSpec>,
        override_tint: Option<ColorRgba>,
    ) {
        if other.is_empty() {
            return;
        }
        let base_vert = self.positions.len() as u32;
        let idx_start = self.indices.len() as u32;
        let normal_mat = transform.inverse().transpose();

        for i in 0..other.positions.len() {
            let p = transform.transform_point3(other.positions[i]);
            let n = safe_normalize(
                normal_mat.transform_vector3(other.normals[i]),
                Vec3::Y,
            );
            let uv = other.uvs.get(i).copied().unwrap_or(Vec2::ZERO);
            let mat_p = match override_mat {
                Some(m) => Vec2::new(m.metallic, m.roughness),
                None => other.mat_params.get(i).copied().unwrap_or(Vec2::ZERO),
            };
            let src_col = other
                .colors
                .get(i)
                .copied()
                .unwrap_or(ColorRgba::new(255, 255, 255, 255));
            let col = match override_tint {
                Some(t) => ColorRgba::new(
                    ((src_col.r as u16 * t.r as u16) / 255) as u8,
                    ((src_col.g as u16 * t.g as u16) / 255) as u8,
                    ((src_col.b as u16 * t.b as u16) / 255) as u8,
                    ((src_col.a as u16 * t.a as u16) / 255) as u8,
                ),
                None => src_col,
            };
            self.positions.push(p);
            self.normals.push(n);
            self.uvs.push(uv);
            self.mat_params.push(mat_p);
            self.colors.push(col);
        }

        for &idx in &other.indices {
            self.indices.push(base_vert + idx);
        }

        if !tag_name.is_empty() {
            let mat = override_mat.unwrap_or_else(|| {
                other
                    .sub_meshes
                    .first()
                    .map(|s| s.material)
                    .unwrap_or_default()
            });
            self.sub_meshes.push(SubMeshTag {
                name: tag_name.to_string(),
                index_start: idx_start,
                index_count: other.indices.len() as u32,
                material: mat,
            });
        }
    }

    pub fn recalculate_smooth_normals(&mut self) {
        self.normals.fill(Vec3::ZERO);
        for tri in self.indices.chunks_exact(3) {
            let i0 = tri[0] as usize;
            let i1 = tri[1] as usize;
            let i2 = tri[2] as usize;
            if i0 >= self.positions.len()
                || i1 >= self.positions.len()
                || i2 >= self.positions.len()
            {
                continue;
            }
            let e1 = self.positions[i1] - self.positions[i0];
            let e2 = self.positions[i2] - self.positions[i0];
            let fn_area = e1.cross(e2);
            self.normals[i0] += fn_area;
            self.normals[i1] += fn_area;
            self.normals[i2] += fn_area;
        }
        for n in &mut self.normals {
            *n = safe_normalize(*n, Vec3::Y);
        }
    }

    pub fn validate_geometry(&self, normal_tolerance: f32) -> bool {
        if self.is_empty() || !self.indices.len().is_multiple_of(3) {
            return false;
        }
        let vcount = self.positions.len();
        if self.normals.len() != vcount
            || self.uvs.len() != vcount
            || self.mat_params.len() != vcount
            || self.colors.len() != vcount
        {
            return false;
        }
        for (&p, &n) in self.positions.iter().zip(self.normals.iter()) {
            if !p.is_finite() || !n.is_finite() {
                return false;
            }
            if (n.length() - 1.0).abs() > normal_tolerance {
                return false;
            }
        }
        self.indices.iter().all(|&i| (i as usize) < vcount)
    }

    pub fn to_gpu_vertices(&self) -> Vec<GpuVertex> {
        let mut out = Vec::with_capacity(self.positions.len());
        for i in 0..self.positions.len() {
            let p = self.positions[i];
            let n = self.normals[i];
            let uv = self.uvs[i];
            let mp = self.mat_params[i];
            let c = self.colors[i];
            out.push(GpuVertex {
                position: p.to_array(),
                normal: n.to_array(),
                uv: uv.to_array(),
                mat_params: mp.to_array(),
                color: [
                    c.r as f32 / 255.0,
                    c.g as f32 / 255.0,
                    c.b as f32 / 255.0,
                    c.a as f32 / 255.0,
                ],
            });
        }
        out
    }

    fn push_vertex(
        &mut self,
        pos: Vec3,
        normal: Vec3,
        uv: Vec2,
        mat: MaterialSpec,
        color: ColorRgba,
    ) -> u32 {
        let idx = self.positions.len() as u32;
        self.positions.push(pos);
        self.normals.push(safe_normalize(normal, Vec3::Y));
        self.uvs.push(uv);
        self.mat_params.push(Vec2::new(mat.metallic, mat.roughness));
        self.colors.push(color);
        idx
    }

    fn push_tri(&mut self, a: u32, b: u32, c: u32) {
        self.indices.push(a);
        self.indices.push(b);
        self.indices.push(c);
    }
}

fn signed_pow(v: f32, e: f32) -> f32 {
    if v == 0.0 {
        0.0
    } else {
        v.signum() * v.abs().powf(e)
    }
}

/// 1. Subdivided icosphere (`subdivisions = 0..=4`; `3` produces 1280 smooth triangles).
pub fn build_loop_icosphere(
    radius: f32,
    subdivisions: u32,
    color: ColorRgba,
    mat: MaterialSpec,
) -> MeshData {
    let t = (1.0 + 5.0_f32.sqrt()) * 0.5;
    let mut dirs = vec![
        Vec3::new(-1.0, t, 0.0).normalize(),
        Vec3::new(1.0, t, 0.0).normalize(),
        Vec3::new(-1.0, -t, 0.0).normalize(),
        Vec3::new(1.0, -t, 0.0).normalize(),
        Vec3::new(0.0, -1.0, t).normalize(),
        Vec3::new(0.0, 1.0, t).normalize(),
        Vec3::new(0.0, -1.0, -t).normalize(),
        Vec3::new(0.0, 1.0, -t).normalize(),
        Vec3::new(t, 0.0, -1.0).normalize(),
        Vec3::new(t, 0.0, 1.0).normalize(),
        Vec3::new(-t, 0.0, -1.0).normalize(),
        Vec3::new(-t, 0.0, 1.0).normalize(),
    ];
    let mut tris: Vec<[u32; 3]> = vec![
        [0, 11, 5],
        [0, 5, 1],
        [0, 1, 7],
        [0, 7, 10],
        [0, 10, 11],
        [1, 5, 9],
        [5, 11, 4],
        [11, 10, 2],
        [10, 7, 6],
        [7, 1, 8],
        [3, 9, 4],
        [3, 4, 2],
        [3, 2, 6],
        [3, 6, 8],
        [3, 8, 9],
        [4, 9, 5],
        [2, 4, 11],
        [6, 2, 10],
        [8, 6, 7],
        [9, 8, 1],
    ];

    let levels = subdivisions.min(4);
    for _ in 0..levels {
        let mut cache: HashMap<(u32, u32), u32> = HashMap::new();
        let mut next_tris = Vec::with_capacity(tris.len() * 4);
        let mut midpoint = |a: u32, b: u32| -> u32 {
            let key = if a < b { (a, b) } else { (b, a) };
            if let Some(&idx) = cache.get(&key) {
                return idx;
            }
            let mid = (dirs[a as usize] + dirs[b as usize]).normalize();
            let idx = dirs.len() as u32;
            dirs.push(mid);
            cache.insert(key, idx);
            idx
        };
        for [a, b, c] in tris {
            let ab = midpoint(a, b);
            let bc = midpoint(b, c);
            let ca = midpoint(c, a);
            next_tris.push([a, ab, ca]);
            next_tris.push([b, bc, ab]);
            next_tris.push([c, ca, bc]);
            next_tris.push([ab, bc, ca]);
        }
        tris = next_tris;
    }

    let mut mesh = MeshData::new();
    for d in dirs {
        let u = 0.5 + d.x.atan2(d.z) / TAU;
        let v = 0.5 - d.y.clamp(-1.0, 1.0).asin() / PI;
        mesh.push_vertex(d * radius, d, Vec2::new(u, v), mat, color);
    }
    for [a, b, c] in tris {
        mesh.push_tri(a, b, c);
    }
    mesh.sub_meshes.push(SubMeshTag {
        name: "Icosphere".to_string(),
        index_start: 0,
        index_count: mesh.indices.len() as u32,
        material: mat,
    });
    mesh
}

/// 2. Parametric superellipsoid for smooth chibi torsos, cheeks, and rounded limbs.
pub fn build_superellipsoid(
    radii: Vec3,
    exp: (f32, f32),
    segs: (u32, u32),
    color: ColorRgba,
    mat: MaterialSpec,
) -> MeshData {
    let (e1, e2) = (exp.0.max(0.15), exp.1.max(0.15));
    let slices = segs.0.max(6);
    let stacks = segs.1.max(4);
    let mut mesh = MeshData::new();

    for st in 0..=stacks {
        let v = st as f32 / stacks as f32;
        let eta = -FRAC_PI_2 + v * PI;
        let c_eta = eta.cos();
        let s_eta = eta.sin();
        for sl in 0..=slices {
            let u = sl as f32 / slices as f32;
            let omega = -PI + u * TAU;
            let c_om = omega.cos();
            let s_om = omega.sin();
            let p = Vec3::new(
                radii.x * signed_pow(c_eta, e1) * signed_pow(c_om, e2),
                radii.y * signed_pow(s_eta, e1),
                radii.z * signed_pow(c_eta, e1) * signed_pow(s_om, e2),
            );
            let n = safe_normalize(
                Vec3::new(
                    p.x / (radii.x * radii.x).max(1e-4),
                    p.y / (radii.y * radii.y).max(1e-4),
                    p.z / (radii.z * radii.z).max(1e-4),
                ),
                Vec3::Y,
            );
            mesh.push_vertex(p, n, Vec2::new(u, v), mat, color);
        }
    }

    let stride = slices + 1;
    for st in 0..stacks {
        for sl in 0..slices {
            let a = st * stride + sl;
            let b = a + 1;
            let c = a + stride;
            let d = c + 1;
            mesh.push_tri(a, c, b);
            mesh.push_tri(b, c, d);
        }
    }
    mesh.recalculate_smooth_normals();
    mesh.sub_meshes.push(SubMeshTag {
        name: "Superellipsoid".to_string(),
        index_start: 0,
        index_count: mesh.indices.len() as u32,
        material: mat,
    });
    mesh
}

/// 3. Tapered capsule for chibi limbs, trunks, horns, and tapered columns.
pub fn build_tapered_capsule(
    r_bottom: f32,
    r_top: f32,
    height: f32,
    segs: (u32, u32),
    color: ColorRgba,
    mat: MaterialSpec,
) -> MeshData {
    let slices = segs.0.max(6);
    let rings = segs.1.max(2);
    let profile = [
        Vec2::new(0.0, -r_bottom * 0.65),
        Vec2::new(r_bottom * 0.85, -r_bottom * 0.35),
        Vec2::new(r_bottom, 0.0),
        Vec2::new(r_bottom + (r_top - r_bottom) * 0.5, height * 0.5),
        Vec2::new(r_top, height),
        Vec2::new(r_top * 0.85, height + r_top * 0.35),
        Vec2::new(0.0, height + r_top * 0.65),
    ];
    build_lathe_catmull_rom(&profile, slices, rings, color, mat)
}

/// 4. Lathe-revolved Catmull-Rom profile mesh (helmets, roofs, flasks, wizard hats, spires).
pub fn build_lathe_catmull_rom(
    profile: &[Vec2],
    radial_segs: u32,
    samples_per_seg: u32,
    color: ColorRgba,
    mat: MaterialSpec,
) -> MeshData {
    let mut mesh = MeshData::new();
    if profile.len() < 2 {
        return mesh;
    }
    let rad = radial_segs.max(6);
    let steps = samples_per_seg.max(1);
    let mut pts = Vec::new();
    let mut tans = Vec::new();

    for i in 0..(profile.len() - 1) {
        let p0 = if i > 0 { profile[i - 1] } else { profile[i] };
        let p1 = profile[i];
        let p2 = profile[i + 1];
        let p3 = if i + 2 < profile.len() {
            profile[i + 2]
        } else {
            profile[i + 1]
        };
        let end_step = if i + 2 == profile.len() { steps } else { steps - 1 };
        for s in 0..=end_step {
            let t = s as f32 / steps as f32;
            pts.push(eval_catmull_rom(p0, p1, p2, p3, t));
            tans.push(eval_catmull_rom_tangent(p0, p1, p2, p3, t));
        }
    }

    let rows = pts.len() as u32;
    for (ri, (&pt, &tan)) in pts.iter().zip(tans.iter()).enumerate() {
        let v = ri as f32 / (rows.saturating_sub(1)).max(1) as f32;
        let r = pt.x.max(0.0);
        let y = pt.y;
        let n_r = tan.y;
        let n_y = -tan.x;
        for si in 0..=rad {
            let u = si as f32 / rad as f32;
            let ang = u * TAU;
            let ca = ang.cos();
            let sa = ang.sin();
            let pos = Vec3::new(ca * r, y, sa * r);
            let n = safe_normalize(Vec3::new(ca * n_r, n_y, sa * n_r), Vec3::Y);
            mesh.push_vertex(pos, n, Vec2::new(u, v), mat, color);
        }
    }

    let stride = rad + 1;
    for r in 0..(rows.saturating_sub(1)) {
        for s in 0..rad {
            let a = r * stride + s;
            let b = a + 1;
            let c = a + stride;
            let d = c + 1;
            mesh.push_tri(a, b, c);
            mesh.push_tri(b, d, c);
        }
    }
    mesh.sub_meshes.push(SubMeshTag {
        name: "LatheCatmullRom".to_string(),
        index_start: 0,
        index_count: mesh.indices.len() as u32,
        material: mat,
    });
    mesh
}

/// 5. Bicubic Bezier surface patch with optional double-sided thickness (capes, banners, wings).
pub fn build_cubic_bezier_patch(
    ctrl: &[[Vec3; 4]; 4],
    segs: (u32, u32),
    thickness: f32,
    color: ColorRgba,
    mat: MaterialSpec,
) -> MeshData {
    let su = segs.0.max(2);
    let sv = segs.1.max(2);
    let half_t = thickness.max(0.005) * 0.5;
    let mut mesh = MeshData::new();

    // Front & back faces.
    for side in [1.0_f32, -1.0_f32] {
        let base = mesh.positions.len() as u32;
        for iu in 0..=su {
            let u = iu as f32 / su as f32;
            for iv in 0..=sv {
                let v = iv as f32 / sv as f32;
                let p = eval_bicubic_bezier_patch(ctrl, u, v);
                let n = eval_bicubic_bezier_normal(ctrl, u, v) * side;
                mesh.push_vertex(p + n * half_t, n, Vec2::new(v, u), mat, color);
            }
        }
        let stride = sv + 1;
        for iu in 0..su {
            for iv in 0..sv {
                let a = base + iu * stride + iv;
                let b = a + 1;
                let c = a + stride;
                let d = c + 1;
                if side > 0.0 {
                    mesh.push_tri(a, c, b);
                    mesh.push_tri(b, c, d);
                } else {
                    mesh.push_tri(a, b, c);
                    mesh.push_tri(b, d, c);
                }
            }
        }
    }

    mesh.sub_meshes.push(SubMeshTag {
        name: "BezierPatch".to_string(),
        index_start: 0,
        index_count: mesh.indices.len() as u32,
        material: mat,
    });
    mesh
}

/// 6. Rounded beveled box using a superellipsoid with crisp flat faces and soft edges.
pub fn build_beveled_box(size: Vec3, bevel: f32, color: ColorRgba, mat: MaterialSpec) -> MeshData {
    let min_dim = size.x.min(size.y).min(size.z).max(0.05);
    let e = (bevel / min_dim * 1.8).clamp(0.18, 0.55);
    build_superellipsoid(size * 0.5, (e, e), (16, 10), color, mat)
}

/// 7. Tapered procedural sword blade centered along +Y.
pub fn build_sword_blade(
    length: f32,
    base_width: f32,
    thickness: f32,
    colors: (ColorRgba, ColorRgba),
    mat: MaterialSpec,
) -> MeshData {
    let (blade_col, edge_col) = colors;
    let hw = base_width * 0.5;
    let ht = thickness * 0.5;
    let mid_y = length * 0.72;
    let mw = hw * 0.78;
    let mt = ht * 0.72;

    let mut mesh = MeshData::new();
    let b_front = mesh.push_vertex(
        Vec3::new(0.0, 0.0, ht),
        Vec3::Z,
        Vec2::new(0.5, 0.0),
        mat,
        blade_col,
    );
    let b_back = mesh.push_vertex(
        Vec3::new(0.0, 0.0, -ht),
        -Vec3::Z,
        Vec2::new(0.5, 0.0),
        mat,
        blade_col,
    );
    let b_left = mesh.push_vertex(
        Vec3::new(-hw, 0.0, 0.0),
        -Vec3::X,
        Vec2::new(0.0, 0.0),
        mat,
        edge_col,
    );
    let b_right = mesh.push_vertex(
        Vec3::new(hw, 0.0, 0.0),
        Vec3::X,
        Vec2::new(1.0, 0.0),
        mat,
        edge_col,
    );

    let m_front = mesh.push_vertex(
        Vec3::new(0.0, mid_y, mt),
        Vec3::Z,
        Vec2::new(0.5, 0.72),
        mat,
        blade_col,
    );
    let m_back = mesh.push_vertex(
        Vec3::new(0.0, mid_y, -mt),
        -Vec3::Z,
        Vec2::new(0.5, 0.72),
        mat,
        blade_col,
    );
    let m_left = mesh.push_vertex(
        Vec3::new(-mw, mid_y, 0.0),
        -Vec3::X,
        Vec2::new(0.0, 0.72),
        mat,
        edge_col,
    );
    let m_right = mesh.push_vertex(
        Vec3::new(mw, mid_y, 0.0),
        Vec3::X,
        Vec2::new(1.0, 0.72),
        mat,
        edge_col,
    );

    let tip = mesh.push_vertex(
        Vec3::new(0.0, length, 0.0),
        Vec3::Y,
        Vec2::new(0.5, 1.0),
        mat,
        edge_col,
    );

    // Lower diamond shaft.
    let quads = [
        (b_left, b_front, m_front, m_left),
        (b_front, b_right, m_right, m_front),
        (b_right, b_back, m_back, m_right),
        (b_back, b_left, m_left, m_back),
    ];
    for (a, b, c, d) in quads {
        mesh.push_tri(a, b, c);
        mesh.push_tri(a, c, d);
    }
    // Tip taper.
    mesh.push_tri(m_left, m_front, tip);
    mesh.push_tri(m_front, m_right, tip);
    mesh.push_tri(m_right, m_back, tip);
    mesh.push_tri(m_back, m_left, tip);

    mesh.recalculate_smooth_normals();
    mesh.sub_meshes.push(SubMeshTag {
        name: "SwordBlade".to_string(),
        index_start: 0,
        index_count: mesh.indices.len() as u32,
        material: mat,
    });
    mesh
}
