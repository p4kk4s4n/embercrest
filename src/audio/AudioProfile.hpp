#pragma once

#include <cstdint>

namespace ec {

struct TempoProfile {
    float bpm = 120.0f;
    float beatIntervalSec = 0.50f;
    float barDurationSec  = 2.00f;
};

struct MixBandGains {
    float subBass         = 0.28f; // 20 - 140 Hz
    float lowMidWarmth    = 0.34f; // 140 - 650 Hz
    float presenceVoice   = 0.24f; // 650 - 2600 Hz
    float brightHarmonics = 0.14f; // 2600 - 8000 Hz
};

struct SfxEnvelopeParams {
    float swordAttackSec = 0.012f;
    float swordDecaySec  = 0.165f;
    float parryPingHz    = 1480.0f;
    float parryDecaySec  = 0.420f;
    float spellSwellSec  = 0.180f;
};

struct VoiceRegisterProfile {
    float baseF0Hz          = 180.0f;
    float pitchSpreadHz     = 32.0f;
    float syllableRateHz    = 6.2f;
    float formantBrightness = 0.50f;
};

struct AudioCalibrationProfile {
    bool analyzedFromFile   = false;
    uint32_t sourceChecksum = 0xE3B36A01u;
    TempoProfile tempo{};
    float ambientRms        = 0.085f;
    float combatRms         = 0.245f;
    float crestFactor       = 4.20f;
    float zeroCrossingRate  = 0.082f;
    MixBandGains bands{};
    SfxEnvelopeParams sfx{};
    VoiceRegisterProfile heroVoice{};  // Bright/snappy mid-register (comical hero quips)
    VoiceRegisterProfile npcVoice{};   // Warm resonant baritone (village NPCs)
    VoiceRegisterProfile enemyVoice{}; // Gravelly low register (Ashfang enemies)
};

// Checked-in calibrated baseline (updated automatically by tools/embercrest_audio_analyzer
// when assets_dev/audio_reference.{wav,mp3,ogg} is analyzed during a native build).
constexpr AudioCalibrationProfile kAudioProfile{
    false,
    0xE3B36A01u,
    {120.0f, 0.5000f, 2.0000f},
    0.085f,
    0.245f,
    4.20f,
    0.082f,
    {0.28f, 0.34f, 0.24f, 0.14f},
    {0.012f, 0.165f, 1480.0f, 0.420f, 0.180f},
    {238.0f, 44.0f, 7.6f, 0.78f}, // Hero: bright & snappy
    {168.0f, 28.0f, 5.4f, 0.48f}, // NPC: warm resonant baritone
    {116.0f, 22.0f, 4.6f, 0.26f}  // Enemy: gravelly low register
};

} // namespace ec
