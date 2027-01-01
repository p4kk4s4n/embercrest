use embercrest_core::math::{lerp_f, smooth_step, ColorRgba, Rng};

/// Pure-CPU RGBA8 image buffer ready for `wgpu` texture upload.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct RgbaImageData {
    pub width: u32,
    pub height: u32,
    pub pixels: Vec<u8>,
}

impl RgbaImageData {
    pub fn filled(width: u32, height: u32, color: ColorRgba) -> Self {
        let count = (width as usize) * (height as usize);
        let mut pixels = Vec::with_capacity(count * 4);
        for _ in 0..count {
            pixels.extend_from_slice(&[color.r, color.g, color.b, color.a]);
        }
        Self {
            width,
            height,
            pixels,
        }
    }

    pub fn set_pixel(&mut self, x: u32, y: u32, color: ColorRgba) {
        if x >= self.width || y >= self.height {
            return;
        }
        let idx = ((y * self.width + x) * 4) as usize;
        self.pixels[idx] = color.r;
        self.pixels[idx + 1] = color.g;
        self.pixels[idx + 2] = color.b;
        self.pixels[idx + 3] = color.a;
    }

    pub fn pixel_at(&self, x: u32, y: u32) -> ColorRgba {
        let idx = ((y * self.width + x) * 4) as usize;
        ColorRgba::new(
            self.pixels[idx],
            self.pixels[idx + 1],
            self.pixels[idx + 2],
            self.pixels[idx + 3],
        )
    }
}

/// 4 tileable 256x256 procedural painterly world textures.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct WorldTextureSet {
    pub grass: RgbaImageData,
    pub cobble: RgbaImageData,
    pub cottage: RgbaImageData,
    pub stronghold: RgbaImageData,
}

fn clamp_byte(v: f32) -> u8 {
    v.clamp(0.0, 255.0) as u8
}

fn hash_tile(x: i32, y: i32, period: i32, seed: u32) -> f32 {
    let wx = x.rem_euclid(period) as u32;
    let wy = y.rem_euclid(period) as u32;
    let mut h = wx
        .wrapping_mul(374_761_393)
        .wrapping_add(wy.wrapping_mul(668_265_263))
        .wrapping_add(seed.wrapping_mul(1_442_695_041));
    h = (h ^ (h >> 13)).wrapping_mul(1_274_126_177);
    h ^= h >> 16;
    (h & 0xFFFF) as f32 / 65_535.0
}

fn tile_noise(x: f32, y: f32, period: i32, seed: u32) -> f32 {
    let ix = x.floor() as i32;
    let iy = y.floor() as i32;
    let fx = x - x.floor();
    let fy = y - y.floor();
    let ux = fx * fx * (3.0 - 2.0 * fx);
    let uy = fy * fy * (3.0 - 2.0 * fy);
    let a = hash_tile(ix, iy, period, seed);
    let b = hash_tile(ix + 1, iy, period, seed);
    let c = hash_tile(ix, iy + 1, period, seed);
    let d = hash_tile(ix + 1, iy + 1, period, seed);
    lerp_f(lerp_f(a, b, ux), lerp_f(c, d, ux), uy)
}

impl WorldTextureSet {
    pub fn generate() -> Self {
        const S: u32 = 256;
        let sf = S as f32;

        // 1. Stylized emerald meadow grass (blade strokes & wildflower speckles).
        let mut grass = RgbaImageData::filled(S, S, ColorRgba::new(226, 236, 212, 255));
        for y in 0..S {
            for x in 0..S {
                let n1 = tile_noise(x as f32 * (8.0 / sf), y as f32 * (8.0 / sf), 8, 11);
                let n2 = tile_noise(x as f32 * (24.0 / sf), y as f32 * (24.0 / sf), 24, 29);
                let shade = 0.86 + n1 * 0.14 + n2 * 0.08;
                grass.set_pixel(
                    x,
                    y,
                    ColorRgba::new(
                        clamp_byte(208.0 * shade),
                        clamp_byte(234.0 * shade),
                        clamp_byte(192.0 * shade),
                        255,
                    ),
                );
            }
        }
        let mut rng = Rng::new(0x64A5_5123);
        for _ in 0..620 {
            let bx = rng.range_int(0, (S - 1) as i32) as u32;
            let by = rng.range_int(0, (S - 1) as i32) as u32;
            let len = rng.range_int(4, 9) as u32;
            let col = if rng.chance(0.55) {
                ColorRgba::new(236, 248, 206, 255)
            } else {
                ColorRgba::new(172, 212, 152, 255)
            };
            for k in 0..len {
                grass.set_pixel((bx + k / 3) % S, (by + S - k) % S, col);
            }
        }
        for _ in 0..38 {
            let fx = rng.range_int(0, (S - 1) as i32) as u32;
            let fy = rng.range_int(0, (S - 1) as i32) as u32;
            let fc = if rng.chance(0.6) {
                ColorRgba::new(255, 242, 184, 255)
            } else {
                ColorRgba::new(248, 224, 232, 255)
            };
            grass.set_pixel(fx, fy, fc);
            grass.set_pixel((fx + 1) % S, fy, fc);
            grass.set_pixel(fx, (fy + 1) % S, fc);
        }

        // 2. Warm cobblestone village roads.
        let mut cobble = RgbaImageData::filled(S, S, ColorRgba::new(156, 136, 110, 255));
        for y in 0..S {
            let row = (y / 32) as i32;
            let ry = y % 32;
            let offset = if row % 2 == 0 { 0 } else { 16 };
            for x in 0..S {
                let sx = (x + offset) % S;
                let col = (sx / 32) as i32;
                let rx = sx % 32;
                let dx = (rx as f32 - 16.0).abs();
                let dy = (ry as f32 - 16.0).abs();
                let mortar = dx > 13.5 || dy > 13.0 || (dx + dy) > 23.0;
                let grain = tile_noise(x as f32 * (16.0 / sf), y as f32 * (16.0 / sf), 16, 73);
                let px_col = if mortar {
                    let m = 0.85 + grain * 0.16;
                    ColorRgba::new(
                        clamp_byte(126.0 * m),
                        clamp_byte(108.0 * m),
                        clamp_byte(88.0 * m),
                        255,
                    )
                } else {
                    let tone = 0.86 + hash_tile(col, row, 8, 97) * 0.18 + grain * 0.10;
                    ColorRgba::new(
                        clamp_byte(208.0 * tone),
                        clamp_byte(188.0 * tone),
                        clamp_byte(156.0 * tone),
                        255,
                    )
                };
                cobble.set_pixel(x, y, px_col);
            }
        }

        // 3. Timber-and-thatch cottage plaster + beams.
        let mut cottage = RgbaImageData::filled(S, S, ColorRgba::new(236, 224, 198, 255));
        for y in 0..S {
            for x in 0..S {
                let n = tile_noise(x as f32 * (12.0 / sf), y as f32 * (12.0 / sf), 12, 141);
                let h_beam = !(14..(S - 14)).contains(&y) || (122..=134).contains(&y);
                let v_beam = !(14..(S - 14)).contains(&x) || (122..=134).contains(&x);
                let px_col = if h_beam || v_beam {
                    let w = 0.82
                        + tile_noise(x as f32 * (32.0 / sf), y as f32 * (6.0 / sf), 32, 151) * 0.24;
                    ColorRgba::new(
                        clamp_byte(168.0 * w),
                        clamp_byte(126.0 * w),
                        clamp_byte(86.0 * w),
                        255,
                    )
                } else {
                    let p = 0.90 + n * 0.14;
                    ColorRgba::new(
                        clamp_byte(242.0 * p),
                        clamp_byte(232.0 * p),
                        clamp_byte(206.0 * p),
                        255,
                    )
                };
                cottage.set_pixel(x, y, px_col);
            }
        }

        // 4. Cracked obsidian stone with glowing ember veins (Ashfang Stronghold).
        let mut stronghold = RgbaImageData::filled(S, S, ColorRgba::new(102, 92, 108, 255));
        for y in 0..S {
            for x in 0..S {
                let n_a = tile_noise(x as f32 * (8.0 / sf), y as f32 * (8.0 / sf), 8, 211);
                let n_b = tile_noise(x as f32 * (16.0 / sf), y as f32 * (16.0 / sf), 16, 239);
                let diff = (n_a - n_b).abs();
                let crack = 1.0 - smooth_step(0.0, 0.048, diff);
                let s = 0.72 + n_a * 0.26 + n_b * 0.14;
                stronghold.set_pixel(
                    x,
                    y,
                    ColorRgba::new(
                        clamp_byte(lerp_f(112.0 * s, 255.0, crack * 0.90)),
                        clamp_byte(lerp_f(100.0 * s, 118.0, crack * 0.85)),
                        clamp_byte(lerp_f(122.0 * s, 42.0, crack * 0.85)),
                        255,
                    ),
                );
            }
        }

        Self {
            grass,
            cobble,
            cottage,
            stronghold,
        }
    }
}

pub fn white_pixel_rgba() -> RgbaImageData {
    RgbaImageData::filled(1, 1, ColorRgba::new(255, 255, 255, 255))
}

/// Generates a crisp 64x64 expressive chibi face decal (eyes, catchlights, blush, smile).
pub fn chibi_face_rgba(iris: ColorRgba, blush: ColorRgba) -> RgbaImageData {
    const S: u32 = 64;
    let mut img = RgbaImageData::filled(S, S, ColorRgba::new(0, 0, 0, 0));
    let dark = ColorRgba::new(34, 24, 38, 255);
    let white = ColorRgba::new(255, 255, 255, 255);

    for y in 0..S {
        for x in 0..S {
            let fx = x as f32;
            let fy = y as f32;
            for cx in [20.0_f32, 44.0_f32] {
                let dx = (fx - cx) / 7.5;
                let dy = (fy - 30.0) / 9.5;
                let d2 = dx * dx + dy * dy;
                if d2 <= 1.0 {
                    if d2 > 0.72 {
                        img.set_pixel(x, y, dark);
                    } else if fy > 31.0 {
                        img.set_pixel(x, y, iris);
                    } else {
                        img.set_pixel(x, y, dark);
                    }
                }
                let hx = fx - (cx - 2.3);
                let hy = fy - 26.5;
                if hx * hx + hy * hy <= 5.5 {
                    img.set_pixel(x, y, white);
                }
                let bx = (fx - cx) / 5.5;
                let by = (fy - 44.0) / 3.0;
                if bx * bx + by * by <= 1.0 {
                    img.set_pixel(x, y, blush);
                }
            }
            let mx = fx - 32.0;
            let my = fy - (45.0 + mx * mx * 0.04);
            if mx.abs() < 6.0 && my.abs() < 1.2 {
                img.set_pixel(x, y, dark);
            }
        }
    }
    img
}
