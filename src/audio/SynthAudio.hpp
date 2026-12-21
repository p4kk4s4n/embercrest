#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>
#include "raylib.h"
#include "audio/AudioProfile.hpp"
#include "core/Config.hpp"
#include "story/ProceduralDialogue.hpp"

namespace ec {

enum class MusicLayer : uint8_t {
    Exploration = 0,
    Combat,
    Boss
};

enum class SfxKind : uint8_t {
    SwordSlash = 0,
    ParryPing,
    BlockThud,
    BowTwang,
    SpellBurst,
    HorseHoof,
    DragonWing,
    DrakefireRoar,
    QuestFanfare,
    AnvilClank,
    MagicShimmer,
    CombatGrunt,
    Count
};

// Calibrated 100% procedural PCM audio & 3-layer adaptive music engine driven by AudioProfile.hpp.
// Zero external runtime audio files; compatible with Desktop & WebAssembly (PLATFORM_WEB).
class SynthAudio {
public:
    // Headless-testable static PCM generators (zero audio device required)
    static std::vector<float> SynthesizeMusicLoop(MusicLayer layer,
                                                  const AudioCalibrationProfile& prof = kAudioProfile,
                                                  int sampleRate = AUDIO_SAMPLE_RATE);

    static std::vector<float> SynthesizeSfx(SfxKind kind,
                                            const AudioCalibrationProfile& prof = kAudioProfile,
                                            int sampleRate = AUDIO_SAMPLE_RATE);

    static std::vector<float> SynthesizeVoiceBlip(VoiceRegisterKind reg,
                                                  int syllables,
                                                  const AudioCalibrationProfile& prof = kAudioProfile,
                                                  uint32_t seed = 1337u,
                                                  int sampleRate = AUDIO_SAMPLE_RATE);

    // Runtime mixer
    bool Init(const AudioCalibrationProfile& prof = kAudioProfile);
    void EnsureUnlockedOnGesture(); // Safe WebAudio gesture unlock for iOS Safari / Android Chrome
    void Shutdown();
    bool IsReady() const { return ready_; }

    void Update(MusicLayer targetLayer, float dt, bool nearForge = false, bool nearHerbalist = false);
    void PlaySfx(SfxKind kind, float pitchJitter = 0.05f);
    void PlayVoiceCadence(VoiceRegisterKind reg, const std::string& lineText);

    void ToggleMute();
    bool IsMuted() const { return muted_; }
    void SetMusicVolume(float v);
    void SetSfxVolume(float v);
    void SetVoiceVolume(float v);
    float MusicVolume() const { return musicVol_; }
    float SfxVolume() const   { return sfxVol_; }
    float VoiceVolume() const { return voiceVol_; }

    MusicLayer ActiveLayer() const { return activeLayer_; }
    float BeatPhase01() const      { return beatPhase_; }
    const AudioCalibrationProfile& Profile() const { return profile_; }
    VoiceRegisterKind LastVoiceRegister() const { return lastVoiceReg_; }

private:
    static Sound CreateSoundFromFloatPcm(const std::vector<float>& pcm, int sampleRate);

    bool ready_ = false;
    bool muted_ = false;
    AudioCalibrationProfile profile_ = kAudioProfile;

    MusicLayer activeLayer_ = MusicLayer::Exploration;
    std::array<float, 3> layerWeights_{1.0f, 0.0f, 0.0f};
    std::array<Sound, 3> musicSounds_{};
    std::array<Sound, static_cast<size_t>(SfxKind::Count)> sfxSounds_{};
    std::array<Sound, 3> voiceSounds_{}; // Hero, NPC, Enemy cached formant blips

    float musicVol_ = 0.55f;
    float sfxVol_   = 0.72f;
    float voiceVol_ = 0.65f;

    float beatTimer_ = 0.0f;
    float beatPhase_ = 0.0f;
    float forgeCueTimer_ = 2.4f;
    float herbCueTimer_  = 3.8f;
    VoiceRegisterKind lastVoiceReg_ = VoiceRegisterKind::Hero;
    uint32_t sfxSeq_ = 1u;
};

} // namespace ec
