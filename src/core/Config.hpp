#pragma once

#include <cstdint>

namespace ec {

constexpr const char* APP_TITLE   = "Embercrest: Vengeance of Oakhaven (Phase 6)";
constexpr const char* APP_VERSION = "0.6.0-phase6";

// Phase 6 Audio & Persistence defaults
constexpr int         AUDIO_SAMPLE_RATE = 22050;
constexpr const char* DEFAULT_SAVE_FILE = "embercrest_save.cfg";

// Window & simulation timing
constexpr int   DEFAULT_WINDOW_WIDTH  = 1280;
constexpr int   DEFAULT_WINDOW_HEIGHT = 720;
constexpr float FIXED_DT              = 1.0f / 60.0f;
constexpr float MAX_FRAME_DT          = 0.1f;

// Phase 3 Action Combat tuning
constexpr float TIMED_PARRY_WINDOW    = 0.18f;
constexpr float IMPACT_HITSTOP_SEC    = 0.040f;
constexpr float PARRY_SLOWMO_SCALE    = 0.25f;
constexpr float PARRY_SLOWMO_DURATION = 0.22f;
constexpr float RIPOSTE_WINDOW_SEC    = 2.4f;
constexpr float GUARD_BREAK_DURATION  = 0.75f;
constexpr float COMBO_RESET_WINDOW    = 0.65f;
constexpr float DODGE_ROLL_DURATION   = 0.42f;
constexpr float DODGE_IFRAME_SEC      = 0.30f;

// Phase 1 camera defaults
constexpr float CAMERA_FOV_DEG        = 50.0f;
constexpr float CAMERA_MIN_DIST       = 4.2f;
constexpr float CAMERA_MAX_DIST       = 16.0f;
constexpr float CAMERA_DEFAULT_DIST   = 8.4f;
constexpr float CAMERA_SHOULDER_X     = 0.72f;
constexpr float CAMERA_PIVOT_Y        = 1.38f;
constexpr float CAMERA_GROUND_CLEAR   = 0.85f;

// Phase 1 sunlit meadow bounds (kept for compatibility with prologue/tests)
constexpr float MEADOW_SIZE           = 240.0f;
constexpr float MEADOW_HALF           = 120.0f;
constexpr int   MEADOW_GRID_N         = 128; // 128x128 = 16,384 verts (<= 65,535 uint16 limit)
constexpr uint64_t MEADOW_SEED        = 0xE3B3C4E501012026ULL;

// Phase 4 Seeded 4 km x 4 km Open World constants
constexpr float WORLD_SIZE_METERS     = 4000.0f;
constexpr float WORLD_HALF_EXTENT     = 2000.0f;
constexpr uint64_t WORLD_SEED         = 0xE3B34C4E57ULL;
constexpr float TERRAIN_CHUNK_SIZE    = 128.0f;
constexpr int   TERRAIN_CHUNK_QUADS   = 24; // 25x25 = 625 verts/chunk
constexpr float WATER_LEVEL           = -2.4f;
constexpr float OAKHAVEN_WORLD_X      = -1150.0f;
constexpr float OAKHAVEN_WORLD_Z      =  1150.0f;
constexpr float STRONGHOLD_WORLD_X    =  1350.0f;
constexpr float STRONGHOLD_WORLD_Z    = -1350.0f;
constexpr float ENEMY_STREAM_RADIUS   =  230.0f;
constexpr float BUILDING_DRAW_DIST    =  540.0f;

// Shadow, fog & cel-outline palette
constexpr float SHADOW_ORTHO_HALF     = 48.0f;
constexpr float FOG_START_DIST        = 110.0f;
constexpr float FOG_END_DIST          = 460.0f;
constexpr float DEFAULT_OUTLINE_WIDTH = 0.026f;

constexpr float SUN_DIR_X             = -0.52f;
constexpr float SUN_DIR_Y             =  0.76f;
constexpr float SUN_DIR_Z             =  0.39f;

constexpr float FOG_R                 = 0.70f;
constexpr float FOG_G                 = 0.81f;
constexpr float FOG_B                 = 0.92f;

// Warm plum-charcoal chibi ink outline color
constexpr unsigned char INK_R         = 34;
constexpr unsigned char INK_G         = 24;
constexpr unsigned char INK_B         = 38;

// Adaptive cross-platform GPU / thermal tiering (Desktop vs Web/Mobile)
enum class GraphicsTier : uint8_t {
    DesktopHigh       = 0,
    MobileWebBalanced = 1
};

struct ThermalQualityConfig {
    GraphicsTier tier         = GraphicsTier::DesktopHigh;
    const char* name          = "DesktopHigh";
    int   shadowResolution    = 2048;
    bool  useMsaaHint         = true;
    bool  fxaaEnabled         = true;
    bool  bloomEnabled        = true;
    float bloomIntensity      = 0.24f;
    float foliageChunkRadius  = 256.0f;
    float drawDistance        = 460.0f;
    int   meadowTreeCount     = 48;
    int   chunkRadius         = 2;  // 5x5 chunks on DesktopHigh, 3x3 on MobileWebBalanced
    int   maxTreesPerChunk    = 22;
};

constexpr ThermalQualityConfig GetQualityConfig(GraphicsTier tier) {
    if (tier == GraphicsTier::MobileWebBalanced) {
        return {
            GraphicsTier::MobileWebBalanced,
            "MobileWebBalanced (1024px / FXAA)",
            1024,
            false,
            true,
            true,
            0.14f,
            160.0f,
            260.0f,
            20,
            1,
            10
        };
    }
    return {
        GraphicsTier::DesktopHigh,
        "DesktopHigh (2048px / MSAA+FXAA)",
        2048,
        true,
        true,
        true,
        0.24f,
        256.0f,
        460.0f,
        48,
        2,
        22
    };
}

constexpr GraphicsTier DefaultGraphicsTier() {
#if defined(PLATFORM_WEB) || defined(PLATFORM_ANDROID)
    return GraphicsTier::MobileWebBalanced;
#else
    return GraphicsTier::DesktopHigh;
#endif
}

} // namespace ec
