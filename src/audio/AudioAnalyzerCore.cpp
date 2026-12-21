#include "audio/AudioAnalyzerCore.hpp"

#include <algorithm>
#include <cmath>
#include <complex>
#include <iomanip>
#include <sstream>
#include <vector>

namespace ec {

namespace AudioAnalyzerCore {

namespace {

constexpr double kPiD = 3.14159265358979323846;

void Radix2Fft(std::vector<std::complex<float>>& a) {
    const size_t n = a.size();
    if (n <= 1) return;

    // Bit-reversal permutation
    for (size_t i = 1, j = 0; i < n; ++i) {
        size_t bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) std::swap(a[i], a[j]);
    }

    for (size_t len = 2; len <= n; len <<= 1) {
        const float ang = static_cast<float>(-2.0 * kPiD / static_cast<double>(len));
        const std::complex<float> wlen(std::cos(ang), std::sin(ang));
        for (size_t i = 0; i < n; i += len) {
            std::complex<float> w(1.0f, 0.0f);
            for (size_t j = 0; j < len / 2; ++j) {
                const std::complex<float> u = a[i + j];
                const std::complex<float> v = a[i + j + len / 2] * w;
                a[i + j] = u + v;
                a[i + j + len / 2] = u - v;
                w *= wlen;
            }
        }
    }
}

float EstimateFramePitchF0(const float* frame, size_t frameLen, int sampleRate, float minHz, float maxHz) {
    const size_t minLag = static_cast<size_t>(std::max(2.0f, static_cast<float>(sampleRate) / maxHz));
    const size_t maxLag = static_cast<size_t>(std::min(static_cast<float>(frameLen / 2), static_cast<float>(sampleRate) / minHz));
    if (maxLag <= minLag + 1) return 0.0f;

    float bestCorr = 0.0f;
    size_t bestLag = minLag;
    for (size_t lag = minLag; lag <= maxLag; ++lag) {
        float num = 0.0f, e0 = 0.0f, e1 = 0.0f;
        const size_t limit = frameLen - lag;
        for (size_t i = 0; i < limit; ++i) {
            const float x = frame[i];
            const float y = frame[i + lag];
            num += x * y;
            e0 += x * x;
            e1 += y * y;
        }
        const float denom = std::sqrt(e0 * e1) + 1e-8f;
        const float corr = num / denom;
        if (corr > bestCorr) {
            bestCorr = corr;
            bestLag = lag;
        }
    }
    return (bestCorr > 0.32f) ? (static_cast<float>(sampleRate) / static_cast<float>(bestLag)) : 0.0f;
}

float ClampSafe(float v, float lo, float hi, float fallback) {
    if (!std::isfinite(v)) return fallback;
    return std::clamp(v, lo, hi);
}

} // namespace

uint32_t ComputeFnv1aChecksum(const float* samples, size_t count) {
    uint32_t hash = 2166136261u;
    const size_t stride = std::max<size_t>(1, count / 4096);
    for (size_t i = 0; i < count; i += stride) {
        const int32_t q = static_cast<int32_t>(samples[i] * 32767.0f);
        hash ^= static_cast<uint32_t>(q & 0xFF);
        hash *= 16777619u;
        hash ^= static_cast<uint32_t>((q >> 8) & 0xFF);
        hash *= 16777619u;
    }
    return hash;
}

AudioCalibrationProfile AnalyzePcmBuffer(const float* monoSamples,
                                         size_t sampleCount,
                                         int sampleRate,
                                         uint32_t checksum,
                                         bool fromFile) {
    AudioCalibrationProfile out = kAudioProfile;
    out.analyzedFromFile = fromFile;
    out.sourceChecksum = checksum;

    if (!monoSamples || sampleCount < static_cast<size_t>(sampleRate / 2) || sampleRate <= 1000) {
        return out;
    }

    // 50ms frame window, 25ms hop
    const size_t winLen = static_cast<size_t>(std::max(128, sampleRate / 20));
    const size_t hopLen = static_cast<size_t>(std::max(64, sampleRate / 40));

    std::vector<float> rmsFrames;
    std::vector<float> zcrFrames;
    std::vector<float> onsetFrames;
    float globalPeak = 0.0f;
    float maxAttackDelta = 0.0f;
    float prevRms = 0.0f;

    std::vector<float> lowF0s, midF0s, highF0s;

    // 4-band FFT accumulation (1024-pt Hann window)
    constexpr size_t kFftSize = 1024;
    std::vector<std::complex<float>> fftBuf(kFftSize);
    double bandSub = 0.0, bandLowMid = 0.0, bandPres = 0.0, bandBright = 0.0;
    size_t fftCount = 0;

    for (size_t pos = 0; pos + winLen <= sampleCount; pos += hopLen) {
        const float* frame = monoSamples + pos;
        double sumSq = 0.0;
        size_t zc = 0;
        for (size_t i = 0; i < winLen; ++i) {
            const float s = frame[i];
            sumSq += static_cast<double>(s) * static_cast<double>(s);
            globalPeak = std::max(globalPeak, std::fabs(s));
            if (i > 0 && ((frame[i - 1] >= 0.0f) != (s >= 0.0f))) ++zc;
        }
        const float rms = static_cast<float>(std::sqrt(sumSq / static_cast<double>(winLen)));
        const float zcr = static_cast<float>(zc) / static_cast<float>(winLen);
        const float onset = std::max(0.0f, rms - prevRms);
        maxAttackDelta = std::max(maxAttackDelta, onset);
        prevRms = rms;

        rmsFrames.push_back(rms);
        zcrFrames.push_back(zcr);
        onsetFrames.push_back(onset);

        // Spectral band energy every 4th frame for speed
        if (fftCount < 160 && ((pos / hopLen) % 4 == 0) && pos + kFftSize <= sampleCount) {
            for (size_t k = 0; k < kFftSize; ++k) {
                const float hann = 0.5f * (1.0f - std::cos(static_cast<float>(2.0 * kPiD * static_cast<double>(k) / static_cast<double>(kFftSize - 1))));
                fftBuf[k] = {monoSamples[pos + k] * hann, 0.0f};
            }
            Radix2Fft(fftBuf);
            const float hzPerBin = static_cast<float>(sampleRate) / static_cast<float>(kFftSize);
            for (size_t k = 1; k < kFftSize / 2; ++k) {
                const float hz = static_cast<float>(k) * hzPerBin;
                const float magSq = std::norm(fftBuf[k]);
                if (hz >= 20.0f && hz < 140.0f)        bandSub += magSq;
                else if (hz >= 140.0f && hz < 650.0f)  bandLowMid += magSq;
                else if (hz >= 650.0f && hz < 2600.0f) bandPres += magSq;
                else if (hz >= 2600.0f && hz < 8000.0f) bandBright += magSq;
            }
            ++fftCount;
        }

        // Voiced F0 register sampling every 3rd frame
        if (rms > 0.04f && ((pos / hopLen) % 3 == 0)) {
            const float f0 = EstimateFramePitchF0(frame, winLen, sampleRate, 78.0f, 360.0f);
            if (f0 > 0.0f) {
                if (f0 < 145.0f)      lowF0s.push_back(f0);
                else if (f0 < 210.0f) midF0s.push_back(f0);
                else                  highF0s.push_back(f0);
            }
        }
    }

    if (rmsFrames.size() >= 8) {
        std::vector<float> sorted = rmsFrames;
        std::sort(sorted.begin(), sorted.end());
        const float amb = sorted[sorted.size() / 4];
        const float cmb = sorted[(sorted.size() * 85) / 100];
        out.ambientRms = ClampSafe(amb, 0.01f, 0.45f, 0.085f);
        out.combatRms  = ClampSafe(std::max(cmb, out.ambientRms * 1.25f), 0.05f, 0.90f, 0.245f);

        float meanRms = 0.0f;
        for (float v : rmsFrames) meanRms += v;
        meanRms /= static_cast<float>(rmsFrames.size());
        out.crestFactor = ClampSafe(globalPeak / std::max(meanRms, 0.005f), 1.5f, 16.0f, 4.2f);
    }

    if (!zcrFrames.empty()) {
        float meanZcr = 0.0f;
        for (float z : zcrFrames) meanZcr += z;
        meanZcr /= static_cast<float>(zcrFrames.size());
        out.zeroCrossingRate = ClampSafe(meanZcr, 0.01f, 0.45f, 0.082f);
    }

    // 1. Tempo / BPM autocorrelation on onset strength envelope (hop = 25ms -> 40 fps)
    const float hopRate = static_cast<float>(sampleRate) / static_cast<float>(hopLen);
    if (onsetFrames.size() > 64) {
        const size_t minLag = static_cast<size_t>(std::max(4.0f, hopRate * 60.0f / 170.0f));
        const size_t maxLag = static_cast<size_t>(std::min(static_cast<float>(onsetFrames.size() / 2), hopRate * 60.0f / 72.0f));
        float bestAc = -1.0f;
        size_t bestLag = static_cast<size_t>(hopRate * 0.5f);
        for (size_t lag = minLag; lag <= maxLag; ++lag) {
            float acc = 0.0f;
            for (size_t i = 0; i + lag < onsetFrames.size(); ++i) {
                acc += onsetFrames[i] * onsetFrames[i + lag];
            }
            if (acc > bestAc) {
                bestAc = acc;
                bestLag = lag;
            }
        }
        float bpm = (60.0f * hopRate) / static_cast<float>(std::max<size_t>(bestLag, 1));
        while (bpm < 90.0f)  bpm *= 2.0f;
        while (bpm > 158.0f) bpm *= 0.5f;
        out.tempo.bpm = ClampSafe(bpm, 90.0f, 158.0f, 120.0f);
        out.tempo.beatIntervalSec = 60.0f / out.tempo.bpm;
        out.tempo.barDurationSec = out.tempo.beatIntervalSec * 4.0f;
    }

    // 2. Normalized 4-band spectral gains
    const double totalBand = bandSub + bandLowMid + bandPres + bandBright;
    if (totalBand > 1e-6) {
        out.bands.subBass         = ClampSafe(static_cast<float>(bandSub / totalBand), 0.12f, 0.50f, 0.28f);
        out.bands.lowMidWarmth    = ClampSafe(static_cast<float>(bandLowMid / totalBand), 0.15f, 0.50f, 0.34f);
        out.bands.presenceVoice   = ClampSafe(static_cast<float>(bandPres / totalBand), 0.12f, 0.45f, 0.24f);
        out.bands.brightHarmonics = ClampSafe(static_cast<float>(bandBright / totalBand), 0.08f, 0.35f, 0.14f);
        const float sumG = out.bands.subBass + out.bands.lowMidWarmth + out.bands.presenceVoice + out.bands.brightHarmonics;
        if (sumG > 0.01f) {
            out.bands.subBass /= sumG;
            out.bands.lowMidWarmth /= sumG;
            out.bands.presenceVoice /= sumG;
            out.bands.brightHarmonics /= sumG;
        }
    }

    // 3. Transient-calibrated SFX envelopes
    const float sharp = ClampSafe(maxAttackDelta * 4.0f, 0.35f, 1.8f, 1.0f);
    out.sfx.swordAttackSec = ClampSafe(0.016f / sharp, 0.006f, 0.025f, 0.012f);
    out.sfx.swordDecaySec  = ClampSafe(0.14f + (1.0f - out.bands.brightHarmonics) * 0.08f, 0.11f, 0.24f, 0.165f);
    out.sfx.parryPingHz    = ClampSafe(1240.0f + out.bands.brightHarmonics * 1650.0f, 1180.0f, 1920.0f, 1480.0f);
    out.sfx.parryDecaySec  = ClampSafe(0.36f + out.bands.presenceVoice * 0.25f, 0.28f, 0.56f, 0.42f);
    out.sfx.spellSwellSec  = ClampSafe(out.tempo.beatIntervalSec * 0.36f, 0.12f, 0.26f, 0.18f);

    // 4. Vocal register baselines (strictly ordered enemyF0 < npcF0 < heroF0)
    auto medianOr = [](std::vector<float>& vals, float fallback) {
        if (vals.empty()) return fallback;
        std::sort(vals.begin(), vals.end());
        return vals[vals.size() / 2];
    };
    const float enemyF0 = ClampSafe(medianOr(lowF0s, 116.0f), 85.0f, 138.0f, 116.0f);
    const float npcF0   = ClampSafe(std::max(medianOr(midF0s, 168.0f), enemyF0 + 36.0f), 146.0f, 198.0f, 168.0f);
    const float heroF0  = ClampSafe(std::max(medianOr(highF0s, 238.0f), npcF0 + 48.0f), 215.0f, 320.0f, 238.0f);

    out.enemyVoice = {enemyF0, 22.0f, 4.6f, 0.26f};
    out.npcVoice   = {npcF0,   28.0f, 5.4f, 0.48f};
    out.heroVoice  = {heroF0,  44.0f, 7.6f, 0.78f};

    return out;
}

std::string EmitAudioProfileHeader(const AudioCalibrationProfile& p, const std::string& sourceLabel) {
    std::ostringstream ss;
    ss << std::fixed << std::setprecision(4);
    ss << "#pragma once\n\n";
    ss << "#include <cstdint>\n\n";
    ss << "namespace ec {\n\n";
    ss << "struct TempoProfile { float bpm; float beatIntervalSec; float barDurationSec; };\n";
    ss << "struct MixBandGains { float subBass; float lowMidWarmth; float presenceVoice; float brightHarmonics; };\n";
    ss << "struct SfxEnvelopeParams { float swordAttackSec; float swordDecaySec; float parryPingHz; float parryDecaySec; float spellSwellSec; };\n";
    ss << "struct VoiceRegisterProfile { float baseF0Hz; float pitchSpreadHz; float syllableRateHz; float formantBrightness; };\n\n";
    ss << "struct AudioCalibrationProfile {\n";
    ss << "    bool analyzedFromFile;\n";
    ss << "    uint32_t sourceChecksum;\n";
    ss << "    TempoProfile tempo;\n";
    ss << "    float ambientRms;\n";
    ss << "    float combatRms;\n";
    ss << "    float crestFactor;\n";
    ss << "    float zeroCrossingRate;\n";
    ss << "    MixBandGains bands;\n";
    ss << "    SfxEnvelopeParams sfx;\n";
    ss << "    VoiceRegisterProfile heroVoice;\n";
    ss << "    VoiceRegisterProfile npcVoice;\n";
    ss << "    VoiceRegisterProfile enemyVoice;\n";
    ss << "};\n\n";
    ss << "// Auto-generated by embercrest_audio_analyzer from: " << sourceLabel << "\n";
    ss << "constexpr AudioCalibrationProfile kAudioProfile{\n";
    ss << "    " << (p.analyzedFromFile ? "true" : "false") << ",\n";
    ss << "    0x" << std::hex << p.sourceChecksum << std::dec << "u,\n";
    ss << "    {" << p.tempo.bpm << "f, " << p.tempo.beatIntervalSec << "f, " << p.tempo.barDurationSec << "f},\n";
    ss << "    " << p.ambientRms << "f,\n";
    ss << "    " << p.combatRms << "f,\n";
    ss << "    " << p.crestFactor << "f,\n";
    ss << "    " << p.zeroCrossingRate << "f,\n";
    ss << "    {" << p.bands.subBass << "f, " << p.bands.lowMidWarmth << "f, " << p.bands.presenceVoice << "f, " << p.bands.brightHarmonics << "f},\n";
    ss << "    {" << p.sfx.swordAttackSec << "f, " << p.sfx.swordDecaySec << "f, " << p.sfx.parryPingHz << "f, " << p.sfx.parryDecaySec << "f, " << p.sfx.spellSwellSec << "f},\n";
    ss << "    {" << p.heroVoice.baseF0Hz << "f, " << p.heroVoice.pitchSpreadHz << "f, " << p.heroVoice.syllableRateHz << "f, " << p.heroVoice.formantBrightness << "f},\n";
    ss << "    {" << p.npcVoice.baseF0Hz << "f, " << p.npcVoice.pitchSpreadHz << "f, " << p.npcVoice.syllableRateHz << "f, " << p.npcVoice.formantBrightness << "f},\n";
    ss << "    {" << p.enemyVoice.baseF0Hz << "f, " << p.enemyVoice.pitchSpreadHz << "f, " << p.enemyVoice.syllableRateHz << "f, " << p.enemyVoice.formantBrightness << "f}\n";
    ss << "};\n\n";
    ss << "} // namespace ec\n";
    return ss.str();
}

std::vector<float> SynthesizeReferenceTestFixture(int sampleRate, float bpm) {
    const size_t total = static_cast<size_t>(sampleRate * 6);
    std::vector<float> pcm(total, 0.0f);
    const float beatSec = 60.0f / bpm;
    for (size_t i = 0; i < total; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(sampleRate);
        const float beatPos = std::fmod(t, beatSec);
        if (t < 3.0f) {
            // Soft ambient exploration pad + gentle mid-register voice phrase
            const float pad = 0.07f * std::sin(2.0f * static_cast<float>(kPiD) * 165.0f * t) +
                              0.04f * std::sin(2.0f * static_cast<float>(kPiD) * 247.5f * t);
            pcm[i] = pad;
        } else {
            // High-energy 120 BPM combat section with kick transients + bright harmonics
            const float kick = 0.42f * std::exp(-beatPos * 16.0f) *
                               std::sin(2.0f * static_cast<float>(kPiD) * (62.0f + 95.0f * std::exp(-beatPos * 28.0f)) * beatPos);
            const float bass = 0.14f * std::sin(2.0f * static_cast<float>(kPiD) * 110.0f * t);
            const float lead = 0.10f * std::sin(2.0f * static_cast<float>(kPiD) * 240.0f * t);
            const float bell = 0.06f * std::exp(-beatPos * 8.0f) * std::sin(2.0f * static_cast<float>(kPiD) * 1480.0f * t);
            pcm[i] = std::clamp(kick + bass + lead + bell, -0.95f, 0.95f);
        }
    }
    return pcm;
}

} // namespace AudioAnalyzerCore

} // namespace ec
