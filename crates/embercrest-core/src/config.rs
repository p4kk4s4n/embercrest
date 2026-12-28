use serde::{Deserialize, Serialize};

pub const APP_TITLE: &str = "Embercrest: Vengeance of Oakhaven";
pub const APP_VERSION: &str = "1.1.1";

// Phase 6 Audio & Persistence defaults
pub const AUDIO_SAMPLE_RATE: u32 = 22_050;
pub const DEFAULT_SAVE_FILE: &str = "embercrest_save.cfg";

// Window & simulation timing
pub const DEFAULT_WINDOW_WIDTH: u32 = 1280;
pub const DEFAULT_WINDOW_HEIGHT: u32 = 720;
pub const FIXED_DT: f32 = 1.0 / 60.0;
pub const MAX_FRAME_DT: f32 = 0.1;

// Phase 3 Action Combat tuning
pub const TIMED_PARRY_WINDOW: f32 = 0.18;
pub const IMPACT_HITSTOP_SEC: f32 = 0.040;
pub const PARRY_SLOWMO_SCALE: f32 = 0.25;
pub const PARRY_SLOWMO_DURATION: f32 = 0.22;
pub const RIPOSTE_WINDOW_SEC: f32 = 2.4;
pub const GUARD_BREAK_DURATION: f32 = 0.75;
pub const COMBO_RESET_WINDOW: f32 = 0.65;
pub const DODGE_ROLL_DURATION: f32 = 0.42;
pub const DODGE_IFRAME_SEC: f32 = 0.30;

// Phase 1 camera defaults
pub const CAMERA_FOV_DEG: f32 = 50.0;
pub const CAMERA_MIN_DIST: f32 = 4.2;
pub const CAMERA_MAX_DIST: f32 = 16.0;
pub const CAMERA_DEFAULT_DIST: f32 = 8.4;
pub const CAMERA_SHOULDER_X: f32 = 0.72;
pub const CAMERA_PIVOT_Y: f32 = 1.38;
pub const CAMERA_GROUND_CLEAR: f32 = 0.85;

// Phase 1 sunlit meadow bounds (kept for compatibility with prologue/tests)
pub const MEADOW_SIZE: f32 = 240.0;
pub const MEADOW_HALF: f32 = 120.0;
pub const MEADOW_GRID_N: usize = 128;
pub const MEADOW_SEED: u64 = 0xE3B3_C4E5_0101_2026;

// Phase 4 Seeded 4 km x 4 km Open World constants
pub const WORLD_SIZE_METERS: f32 = 4000.0;
pub const WORLD_HALF_EXTENT: f32 = 2000.0;
pub const WORLD_SEED: u64 = 0x0000_00E3_B34C_4E57;
pub const TERRAIN_CHUNK_SIZE: f32 = 128.0;
pub const TERRAIN_CHUNK_QUADS: usize = 24;
pub const WATER_LEVEL: f32 = -2.4;
pub const OAKHAVEN_WORLD_X: f32 = -1150.0;
pub const OAKHAVEN_WORLD_Z: f32 = 1150.0;
pub const STRONGHOLD_WORLD_X: f32 = 1350.0;
pub const STRONGHOLD_WORLD_Z: f32 = -1350.0;
pub const ENEMY_STREAM_RADIUS: f32 = 230.0;
pub const BUILDING_DRAW_DIST: f32 = 540.0;

// Shadow, fog & cel-outline palette
pub const SHADOW_ORTHO_HALF: f32 = 48.0;
pub const FOG_START_DIST: f32 = 140.0;
pub const FOG_END_DIST: f32 = 650.0;
pub const DEFAULT_OUTLINE_WIDTH: f32 = 0.026;

pub const SUN_DIR_X: f32 = -0.52;
pub const SUN_DIR_Y: f32 = 0.76;
pub const SUN_DIR_Z: f32 = 0.39;

pub const FOG_R: f32 = 0.86;
pub const FOG_G: f32 = 0.84;
pub const FOG_B: f32 = 0.76;

// Warm plum-charcoal chibi ink outline color
pub const INK_R: u8 = 34;
pub const INK_G: u8 = 24;
pub const INK_B: u8 = 38;

/// Adaptive cross-platform GPU / thermal tiering (Desktop vs Web/Mobile).
#[repr(u8)]
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq, Hash, Serialize, Deserialize)]
pub enum GraphicsTier {
    #[default]
    DesktopHigh = 0,
    MobileWebBalanced = 1,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct ThermalQualityConfig {
    pub tier: GraphicsTier,
    pub name: &'static str,
    pub shadow_resolution: u32,
    pub use_msaa_hint: bool,
    pub fxaa_enabled: bool,
    pub bloom_enabled: bool,
    pub bloom_intensity: f32,
    pub foliage_chunk_radius: f32,
    pub draw_distance: f32,
    pub meadow_tree_count: usize,
    pub chunk_radius: i32,
    pub max_trees_per_chunk: usize,
}

pub const fn get_quality_config(tier: GraphicsTier) -> ThermalQualityConfig {
    match tier {
        GraphicsTier::MobileWebBalanced => ThermalQualityConfig {
            tier: GraphicsTier::MobileWebBalanced,
            name: "MobileWebBalanced (1024px / FXAA)",
            shadow_resolution: 1024,
            use_msaa_hint: false,
            fxaa_enabled: true,
            bloom_enabled: true,
            bloom_intensity: 0.14,
            foliage_chunk_radius: 160.0,
            draw_distance: 260.0,
            meadow_tree_count: 20,
            chunk_radius: 1,
            max_trees_per_chunk: 10,
        },
        GraphicsTier::DesktopHigh => ThermalQualityConfig {
            tier: GraphicsTier::DesktopHigh,
            name: "DesktopHigh (2048px / MSAA+FXAA)",
            shadow_resolution: 2048,
            use_msaa_hint: true,
            fxaa_enabled: true,
            bloom_enabled: true,
            bloom_intensity: 0.24,
            foliage_chunk_radius: 256.0,
            draw_distance: 460.0,
            meadow_tree_count: 48,
            chunk_radius: 2,
            max_trees_per_chunk: 22,
        },
    }
}

pub const fn default_graphics_tier() -> GraphicsTier {
    if cfg!(target_arch = "wasm32") || cfg!(target_os = "android") {
        GraphicsTier::MobileWebBalanced
    } else {
        GraphicsTier::DesktopHigh
    }
}
