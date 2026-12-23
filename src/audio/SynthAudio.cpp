#include "audio/SynthAudio.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include "core/MathUtils.hpp"

#if defined(PLATFORM_WEB)
#include <emscripten.h>
#endif

namespace ec {

namespace {

constexpr float kAudioTwoPi = 6.28318530717958647692f;

float HashNoise(uint32_t& state) {
    state = state * 1664525u + 1013904223u;
    return (static_cast<float>(state >> 8) / 8388608.0f) - 1.0f;
}

float SoftLimit(float x) {
    return std::clamp(std::tanh(x) * 0.94f, -0.95f, 0.95f);
}

void ApplyLoopSmoothEnds(std::vector<float>& pcm, size_t fadeSamples = 96) {
    if (pcm.size() < fadeSamples * 2 + 4) return;
    for (size_t i = 0; i < fadeSamples; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(fadeSamples);
        const float env = 0.5f - 0.5f * std::cos(t * kPi);
        pcm[i] *= env;
        pcm[pcm.size() - 1 - i] *= env;
    }
    pcm.front() = 0.0f;
    pcm.back() = 0.0f;
}

float QuantizeLoopFreq(float hz, float loopDurSec) {
    const float cycles = std::max(1.0f, std::round(hz * loopDurSec));
    return cycles / loopDurSec;
}

} // namespace

std::vector<float> SynthAudio::SynthesizeMusicLoop(MusicLayer layer,
                                                   const AudioCalibrationProfile& prof,
                                                   int sampleRate) {
    const float bpm = std::clamp(prof.tempo.bpm, 90.0f, 158.0f);
    const float beatSec = 60.0f / bpm;
    const float barSec = beatSec * 4.0f;
    const float loopSec = barSec * 4.0f; // 4-bar seamless loop (~8s at 120 BPM)
    const size_t total = static_cast<size_t>(std::max(1024.0f, loopSec * static_cast<float>(sampleRate)));
    std::vector<float> pcm(total, 0.0f);
    uint32_t rng = 0xA0D10001u + static_cast<uint32_t>(layer) * 97u;

    const float subG  = std::clamp(prof.bands.subBass * 1.15f, 0.15f, 0.48f);
    const float warmG = std::clamp(prof.bands.lowMidWarmth * 1.05f, 0.15f, 0.48f);
    const float presG = std::clamp(prof.bands.presenceVoice * 1.05f, 0.12f, 0.42f);
    const float brG   = std::clamp(prof.bands.brightHarmonics * 1.25f, 0.10f, 0.40f);

    static const float kExpChords[4]  = {220.0f, 174.61f, 261.63f, 196.0f}; // Am - F - C - G
    static const float kExpMelody[16] = {440, 523.25f, 659.25f, 523.25f, 349.23f, 440, 523.25f, 698.46f,
                                         523.25f, 659.25f, 783.99f, 659.25f, 392, 493.88f, 587.33f, 493.88f};
    static const float kCmbBass[8]    = {110, 110, 130.81f, 146.83f, 98, 98, 123.47f, 130.81f};
    static const float kCmbLead[16]   = {440, 493.88f, 523.25f, 659.25f, 587.33f, 523.25f, 493.88f, 440,
                                         392, 440, 493.88f, 587.33f, 659.25f, 587.33f, 523.25f, 659.25f};
    static const float kBossBass[4]   = {82.41f, 77.78f, 73.42f, 65.41f}; // E1 - Eb1 - D1 - C1

    for (size_t i = 0; i < total; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(sampleRate);
        const int bar = std::min(3, static_cast<int>(t / barSec));
        const int beatIdx = static_cast<int>(t / beatSec) % 16;
        const float beatLocal = std::fmod(t, beatSec);
        const float eighthLocal = std::fmod(t, beatSec * 0.5f);
        float sample = 0.0f;

        if (layer == MusicLayer::Exploration) {
            const float root = QuantizeLoopFreq(kExpChords[bar], loopSec);
            const float fifth = QuantizeLoopFreq(root * 1.498f, loopSec);
            const float pad = (std::sin(kAudioTwoPi * root * t) + 0.55f * std::sin(kAudioTwoPi * fifth * t)) * 0.16f * warmG;
            const float bass = std::sin(kAudioTwoPi * (root * 0.5f) * t) * std::exp(-beatLocal * 3.8f) * 0.24f * subG;
            const float melHz = QuantizeLoopFreq(kExpMelody[beatIdx], loopSec);
            const float celesta = std::sin(kAudioTwoPi * melHz * t) * std::exp(-beatLocal * 6.5f) * 0.22f * brG;
            const float wind = HashNoise(rng) * 0.025f * (0.6f + 0.4f * std::sin(kAudioTwoPi * 0.25f * t));
            sample = (pad + bass + celesta + wind) * 1.45f;
        } else if (layer == MusicLayer::Combat) {
            // Driving 4-on-the-floor kick + snare + white-noise hi-hat
            const float kick = std::exp(-beatLocal * 18.0f) *
                               std::sin(kAudioTwoPi * (56.0f + 92.0f * std::exp(-beatLocal * 28.0f)) * beatLocal) * 0.46f * subG;
            const float snare = ((beatIdx % 2 == 1) ? (HashNoise(rng) * std::exp(-beatLocal * 22.0f) * 0.26f) : 0.0f);
            const float hat = HashNoise(rng) * std::exp(-eighthLocal * 42.0f) * 0.08f * brG;

            const float bHz = QuantizeLoopFreq(kCmbBass[beatIdx % 8], loopSec);
            const float bass = ((std::sin(kAudioTwoPi * bHz * t) > 0.0f) ? 1.0f : -1.0f) *
                               std::exp(-eighthLocal * 5.0f) * 0.14f * warmG;

            const float lHz = QuantizeLoopFreq(kCmbLead[beatIdx], loopSec);
            const float sq = ((std::sin(kAudioTwoPi * lHz * t) > 0.0f) ? 1.0f : -1.0f) * 0.09f * presG;
            const float fmBell = std::sin(kAudioTwoPi * lHz * t + 1.2f * std::sin(kAudioTwoPi * lHz * 2.0f * t)) *
                                 std::exp(-beatLocal * 8.0f) * 0.14f * brG;
            sample = (kick + snare + hat + bass + sq + fmBell) * 1.55f;
        } else {
            // Dark Stronghold / Boss Escalation: detuned sawtooth bass + ominous war-drum pulses
            const float root = QuantizeLoopFreq(kBossBass[bar], loopSec);
            const float saw1 = 2.0f * std::fmod(t * root, 1.0f) - 1.0f;
            const float saw2 = 2.0f * std::fmod(t * root * 1.008f, 1.0f) - 1.0f;
            const float darkBass = (saw1 + saw2) * 0.16f * (subG + warmG * 0.5f);
            const float drum = std::exp(-beatLocal * 12.0f) *
                               std::sin(kAudioTwoPi * (48.0f + 70.0f * std::exp(-beatLocal * 18.0f)) * beatLocal) * 0.52f;
            const float gong = std::sin(kAudioTwoPi * QuantizeLoopFreq(root * 4.0f, loopSec) * t) *
                               std::exp(-eighthLocal * 7.5f) * 0.12f * brG;
            sample = (darkBass + drum + gong) * 1.35f;
        }

        pcm[i] = SoftLimit(sample);
    }

    ApplyLoopSmoothEnds(pcm, 96);
    return pcm;
}

std::vector<float> SynthAudio::SynthesizeSfx(SfxKind kind,
                                             const AudioCalibrationProfile& prof,
                                             int sampleRate) {
    float dur = 0.25f;
    switch (kind) {
        case SfxKind::SwordSlash:    dur = prof.sfx.swordAttackSec + prof.sfx.swordDecaySec + 0.08f; break;
        case SfxKind::ParryPing:     dur = prof.sfx.parryDecaySec + 0.12f; break;
        case SfxKind::BlockThud:     dur = 0.22f; break;
        case SfxKind::BowTwang:      dur = 0.28f; break;
        case SfxKind::SpellBurst:    dur = prof.sfx.spellSwellSec + 0.34f; break;
        case SfxKind::HorseHoof:     dur = 0.16f; break;
        case SfxKind::DragonWing:    dur = 0.42f; break;
        case SfxKind::DrakefireRoar: dur = 0.65f; break;
        case SfxKind::QuestFanfare:  dur = 0.85f; break;
        case SfxKind::AnvilClank:    dur = 0.38f; break;
        case SfxKind::MagicShimmer:  dur = 0.48f; break;
        case SfxKind::CombatGrunt:   dur = 0.18f; break;
        default: break;
    }

    const size_t total = static_cast<size_t>(std::max(256.0f, dur * static_cast<float>(sampleRate)));
    std::vector<float> pcm(total, 0.0f);
    uint32_t rng = 0x5F810001u + static_cast<uint32_t>(kind) * 313u;

    for (size_t i = 0; i < total; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(sampleRate);
        const float u = static_cast<float>(i) / static_cast<float>(total);
        float s = 0.0f;

        switch (kind) {
            case SfxKind::SwordSlash: {
                const float env = (t < prof.sfx.swordAttackSec)
                    ? (t / std::max(0.001f, prof.sfx.swordAttackSec))
                    : std::exp(-(t - prof.sfx.swordAttackSec) / std::max(0.02f, prof.sfx.swordDecaySec * 0.45f));
                const float whoosh = HashNoise(rng) * env * 0.52f;
                const float sweep = std::sin(kAudioTwoPi * LerpF(980.0f, 240.0f, u) * t) * env * 0.28f;
                s = whoosh + sweep;
                break;
            }
            case SfxKind::ParryPing: {
                const float env = std::exp(-t / std::max(0.05f, prof.sfx.parryDecaySec * 0.42f));
                const float f0 = prof.sfx.parryPingHz;
                s = (std::sin(kAudioTwoPi * f0 * t) * 0.48f +
                     std::sin(kAudioTwoPi * f0 * 1.498f * t) * 0.28f +
                     std::sin(kAudioTwoPi * f0 * 2.75f * t) * 0.16f) * env;
                break;
            }
            case SfxKind::BlockThud: {
                const float env = std::exp(-t * 18.0f);
                s = (std::sin(kAudioTwoPi * LerpF(150.0f, 52.0f, u) * t) * 0.65f + HashNoise(rng) * 0.22f) * env;
                break;
            }
            case SfxKind::BowTwang: {
                const float env = std::exp(-t * 14.0f);
                s = std::sin(kAudioTwoPi * LerpF(320.0f, 185.0f, u) * t) * env * 0.62f;
                break;
            }
            case SfxKind::SpellBurst: {
                const float env = std::sin(u * kPi) * (1.0f - u * 0.35f);
                const float shimmer = std::sin(kAudioTwoPi * LerpF(340.0f, 1120.0f, u) * t + 2.0f * std::sin(kAudioTwoPi * 36.0f * t));
                s = (shimmer * 0.44f + HashNoise(rng) * 0.18f) * env;
                break;
            }
            case SfxKind::HorseHoof: {
                const float env = std::exp(-t * 34.0f);
                s = (std::sin(kAudioTwoPi * LerpF(240.0f, 95.0f, u) * t) * 0.55f + HashNoise(rng) * 0.35f) * env;
                break;
            }
            case SfxKind::DragonWing: {
                const float env = std::sin(u * kPi);
                s = (HashNoise(rng) * 0.48f + std::sin(kAudioTwoPi * 68.0f * t) * 0.22f) * env;
                break;
            }
            case SfxKind::DrakefireRoar: {
                const float env = std::min(1.0f, t * 14.0f) * std::exp(-t * 2.4f);
                s = (HashNoise(rng) * 0.52f + std::sin(kAudioTwoPi * (88.0f + 18.0f * std::sin(kAudioTwoPi * 12.0f * t)) * t) * 0.38f) * env;
                break;
            }
            case SfxKind::QuestFanfare: {
                static const float kNotes[4] = {523.25f, 659.25f, 783.99f, 1046.50f};
                const int ni = std::min(3, static_cast<int>(u * 4.0f));
                const float localT = std::fmod(t, dur * 0.25f);
                const float env = std::exp(-localT * 6.0f);
                s = (std::sin(kAudioTwoPi * kNotes[ni] * t) * 0.48f +
                     std::sin(kAudioTwoPi * kNotes[ni] * 2.0f * t) * 0.16f) * env;
                break;
            }
            case SfxKind::AnvilClank: {
                const float env = std::exp(-t * 9.5f);
                s = (std::sin(kAudioTwoPi * 1820.0f * t) * 0.35f + std::sin(kAudioTwoPi * 2680.0f * t) * 0.22f) * env;
                break;
            }
            case SfxKind::MagicShimmer: {
                const float env = std::sin(u * kPi);
                s = (std::sin(kAudioTwoPi * 1180.0f * t) + std::sin(kAudioTwoPi * 1480.0f * t) + std::sin(kAudioTwoPi * 1760.0f * t)) * 0.16f * env;
                break;
            }
            case SfxKind::CombatGrunt: {
                const float env = std::sin(u * kPi);
                s = (std::sin(kAudioTwoPi * LerpF(165.0f, 105.0f, u) * t) * 0.42f + HashNoise(rng) * 0.22f) * env;
                break;
            }
            default: break;
        }
        pcm[i] = SoftLimit(s);
    }

    ApplyLoopSmoothEnds(pcm, 32);
    return pcm;
}

std::vector<float> SynthAudio::SynthesizeVoiceBlip(VoiceRegisterKind reg,
                                                   int syllables,
                                                   const AudioCalibrationProfile& prof,
                                                   uint32_t seed,
                                                   int sampleRate) {
    const VoiceRegisterProfile& vp = (reg == VoiceRegisterKind::Hero) ? prof.heroVoice
                                   : ((reg == VoiceRegisterKind::Npc) ? prof.npcVoice : prof.enemyVoice);
    const int nSyl = std::clamp(syllables, 1, 8);
    const float sylDur = 1.0f / std::max(3.0f, vp.syllableRateHz);
    const float totalDur = sylDur * static_cast<float>(nSyl);
    const size_t total = static_cast<size_t>(std::max(256.0f, totalDur * static_cast<float>(sampleRate)));
    std::vector<float> pcm(total, 0.0f);
    uint32_t rng = seed ^ 0x9E3779B9u;

    for (int k = 0; k < nSyl; ++k) {
        const size_t start = static_cast<size_t>(static_cast<float>(k) * sylDur * static_cast<float>(sampleRate));
        const size_t end = std::min(total, static_cast<size_t>(static_cast<float>(k + 1) * sylDur * static_cast<float>(sampleRate)));
        const float jitter = HashNoise(rng) * vp.pitchSpreadHz;
        const float f0 = std::max(72.0f, vp.baseF0Hz + jitter);
        const float f2 = f0 * (2.2f + vp.formantBrightness * 1.4f);

        for (size_t i = start; i < end; ++i) {
            const float u = static_cast<float>(i - start) / static_cast<float>(std::max<size_t>(1, end - start));
            const float t = static_cast<float>(i) / static_cast<float>(sampleRate);
            const float env = std::sin(u * kPi);
            const float core = std::sin(kAudioTwoPi * f0 * t) * 0.45f +
                               std::sin(kAudioTwoPi * f2 * t) * (0.18f + vp.formantBrightness * 0.14f);
            const float grit = (reg == VoiceRegisterKind::Enemy) ? (HashNoise(rng) * 0.14f) : 0.0f;
            pcm[i] = SoftLimit((core + grit) * env);
        }
    }

    ApplyLoopSmoothEnds(pcm, 24);
    return pcm;
}

Sound SynthAudio::CreateSoundFromFloatPcm(const std::vector<float>& pcm, int sampleRate) {
    Wave w{};
    w.frameCount = static_cast<unsigned int>(pcm.size());
    w.sampleRate = static_cast<unsigned int>(sampleRate);
    w.sampleSize = 16;
    w.channels = 1;
    int16_t* data = static_cast<int16_t*>(MemAlloc(static_cast<unsigned int>(pcm.size() * sizeof(int16_t))));
    for (size_t i = 0; i < pcm.size(); ++i) {
        const float c = std::clamp(pcm[i], -0.99f, 0.99f);
        data[i] = static_cast<int16_t>(c * 32767.0f);
    }
    w.data = data;
    Sound s = LoadSoundFromWave(w);
    UnloadWave(w);
    return s;
}

bool SynthAudio::Init(const AudioCalibrationProfile& prof) {
    profile_ = prof;
#if defined(PLATFORM_WEB)
    // Defer WebAudio device initialization until the first user gesture (prevents startup stalls/errors on mobile browsers)
    ready_ = false;
    return true;
#else
    if (!IsAudioDeviceReady()) {
        InitAudioDevice();
    }
    if (!IsAudioDeviceReady()) {
        ready_ = false;
        return false;
    }

    for (int i = 0; i < 3; ++i) {
        musicSounds_[static_cast<size_t>(i)] = CreateSoundFromFloatPcm(
            SynthesizeMusicLoop(static_cast<MusicLayer>(i), profile_, AUDIO_SAMPLE_RATE), AUDIO_SAMPLE_RATE);
        SetSoundVolume(musicSounds_[static_cast<size_t>(i)], (i == 0) ? musicVol_ : 0.0f);
        PlaySound(musicSounds_[static_cast<size_t>(i)]);
    }

    for (int i = 0; i < static_cast<int>(SfxKind::Count); ++i) {
        sfxSounds_[static_cast<size_t>(i)] = CreateSoundFromFloatPcm(
            SynthesizeSfx(static_cast<SfxKind>(i), profile_, AUDIO_SAMPLE_RATE), AUDIO_SAMPLE_RATE);
    }

    for (int i = 0; i < 3; ++i) {
        voiceSounds_[static_cast<size_t>(i)] = CreateSoundFromFloatPcm(
            SynthesizeVoiceBlip(static_cast<VoiceRegisterKind>(i), 4, profile_, 700u + static_cast<uint32_t>(i) * 97u, AUDIO_SAMPLE_RATE),
            AUDIO_SAMPLE_RATE);
    }

    ready_ = true;
    return true;
#endif
}

void SynthAudio::EnsureUnlockedOnGesture() {
#if defined(PLATFORM_WEB)
    if (!ready_) {
        if (!IsAudioDeviceReady()) InitAudioDevice();
        if (IsAudioDeviceReady()) {
            for (int i = 0; i < 3; ++i) {
                musicSounds_[static_cast<size_t>(i)] = CreateSoundFromFloatPcm(
                    SynthesizeMusicLoop(static_cast<MusicLayer>(i), profile_, AUDIO_SAMPLE_RATE), AUDIO_SAMPLE_RATE);
                SetSoundVolume(musicSounds_[static_cast<size_t>(i)], (i == 0) ? musicVol_ : 0.0f);
                PlaySound(musicSounds_[static_cast<size_t>(i)]);
            }
            for (int i = 0; i < static_cast<int>(SfxKind::Count); ++i) {
                sfxSounds_[static_cast<size_t>(i)] = CreateSoundFromFloatPcm(
                    SynthesizeSfx(static_cast<SfxKind>(i), profile_, AUDIO_SAMPLE_RATE), AUDIO_SAMPLE_RATE);
            }
            for (int i = 0; i < 3; ++i) {
                voiceSounds_[static_cast<size_t>(i)] = CreateSoundFromFloatPcm(
                    SynthesizeVoiceBlip(static_cast<VoiceRegisterKind>(i), 4, profile_, 700u + static_cast<uint32_t>(i) * 97u, AUDIO_SAMPLE_RATE),
                    AUDIO_SAMPLE_RATE);
            }
            ready_ = true;
        }
    }
    EM_ASM({
        try {
            if (window.Module && window.Module.miniaudio && window.Module.miniaudio.devices) {
                Object.values(window.Module.miniaudio.devices).forEach(function (d) {
                    if (d && d.webaudio && d.webaudio.state === 'suspended') d.webaudio.resume();
                });
            }
        } catch (e) {}
    });
#endif
}

void SynthAudio::Shutdown() {
    if (!ready_) return;
    for (auto& s : musicSounds_) if (s.frameCount > 0) UnloadSound(s);
    for (auto& s : sfxSounds_)   if (s.frameCount > 0) UnloadSound(s);
    for (auto& s : voiceSounds_) if (s.frameCount > 0) UnloadSound(s);
    musicSounds_ = {};
    sfxSounds_ = {};
    voiceSounds_ = {};
    if (IsAudioDeviceReady()) CloseAudioDevice();
    ready_ = false;
}

void SynthAudio::Update(MusicLayer targetLayer, float dt, bool nearForge, bool nearHerbalist) {
    activeLayer_ = targetLayer;
    const float beatSec = std::max(0.2f, profile_.tempo.beatIntervalSec);
    beatTimer_ += dt;
    beatPhase_ = std::fmod(beatTimer_, beatSec) / beatSec;

    if (!ready_) return;

    // Seamless crossfade between Exploration / Combat / Boss layers
    const float fadeSpeed = 2.6f;
    for (int i = 0; i < 3; ++i) {
        const float targetW = (static_cast<int>(targetLayer) == i) ? 1.0f : 0.0f;
        layerWeights_[static_cast<size_t>(i)] = ExpDecay(layerWeights_[static_cast<size_t>(i)], targetW, fadeSpeed, dt);
        const float vol = muted_ ? 0.0f : (musicVol_ * layerWeights_[static_cast<size_t>(i)]);
        Sound& ms = musicSounds_[static_cast<size_t>(i)];
        SetSoundVolume(ms, vol);
        if (!IsSoundPlaying(ms)) PlaySound(ms);
    }

    // Proximity diegetic village audio cues
    if (!muted_ && nearForge) {
        forgeCueTimer_ -= dt;
        if (forgeCueTimer_ <= 0.0f) {
            forgeCueTimer_ = 3.2f;
            PlaySfx(SfxKind::AnvilClank, 0.06f);
        }
    }
    if (!muted_ && nearHerbalist) {
        herbCueTimer_ -= dt;
        if (herbCueTimer_ <= 0.0f) {
            herbCueTimer_ = 4.6f;
            PlaySfx(SfxKind::MagicShimmer, 0.05f);
        }
    }
}

void SynthAudio::PlaySfx(SfxKind kind, float pitchJitter) {
    if (!ready_ || muted_) return;
    const size_t idx = static_cast<size_t>(kind);
    if (idx >= sfxSounds_.size()) return;
    Sound& s = sfxSounds_[idx];
    const float j = 1.0f + HashNoise(sfxSeq_) * pitchJitter;
    SetSoundPitch(s, std::clamp(j, 0.85f, 1.18f));
    SetSoundVolume(s, sfxVol_);
    PlaySound(s);
}

void SynthAudio::PlayVoiceCadence(VoiceRegisterKind reg, const std::string& lineText) {
    lastVoiceReg_ = reg;
    if (!ready_ || muted_) return;
    const size_t idx = static_cast<size_t>(reg);
    if (idx >= voiceSounds_.size()) return;
    Sound& s = voiceSounds_[idx];
    const float lenBias = ClampF(static_cast<float>(lineText.size()) / 42.0f, 0.88f, 1.14f);
    SetSoundPitch(s, lenBias + HashNoise(sfxSeq_) * 0.04f);
    SetSoundVolume(s, voiceVol_);
    PlaySound(s);
}

void SynthAudio::ToggleMute() {
    muted_ = !muted_;
}

void SynthAudio::SetMusicVolume(float v) { musicVol_ = std::clamp(v, 0.0f, 1.0f); }
void SynthAudio::SetSfxVolume(float v)   { sfxVol_ = std::clamp(v, 0.0f, 1.0f); }
void SynthAudio::SetVoiceVolume(float v) { voiceVol_ = std::clamp(v, 0.0f, 1.0f); }

} // namespace ec
