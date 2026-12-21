#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>
#include "raylib.h"
#include "audio/AudioAnalyzerCore.hpp"

namespace {

std::vector<float> ExtractMonoFloatSamples(const Wave& w) {
    Wave copy = WaveCopy(w);
    WaveFormat(&copy, 22050, 32, 1); // Convert to mono 32-bit float PCM
    const float* raw = static_cast<const float*>(copy.data);
    std::vector<float> out(raw, raw + static_cast<size_t>(copy.frameCount));
    UnloadWave(copy);
    return out;
}

} // namespace

int main(int argc, char** argv) {
    namespace fs = std::filesystem;

    std::string inputPath;
    if (argc >= 2) {
        inputPath = argv[1];
    } else {
        const char* candidates[3] = {
            "assets_dev/audio_reference.wav",
            "assets_dev/audio_reference.mp3",
            "assets_dev/audio_reference.ogg"
        };
        for (const char* c : candidates) {
            if (fs::exists(c)) {
                inputPath = c;
                break;
            }
        }
    }

    if (inputPath.empty() || !fs::exists(inputPath)) {
        std::cout << "[AudioAnalyzer] No reference audio found in assets_dev/. "
                     "Retaining checked-in src/audio/AudioProfile.hpp baseline.\n";
        return 0;
    }

    Wave wave = LoadWave(inputPath.c_str());
    if (wave.data == nullptr || wave.frameCount == 0) {
        std::cerr << "[AudioAnalyzer] Failed to decode: " << inputPath
                  << ". Retaining existing AudioProfile.hpp.\n";
        return 0;
    }

    std::vector<float> mono = ExtractMonoFloatSamples(wave);
    UnloadWave(wave);

    const uint32_t checksum = ec::AudioAnalyzerCore::ComputeFnv1aChecksum(mono.data(), mono.size());
    const ec::AudioCalibrationProfile prof = ec::AudioAnalyzerCore::AnalyzePcmBuffer(
        mono.data(), mono.size(), 22050, checksum, true);

    const std::string outPath = (argc >= 3) ? argv[2] : "src/audio/AudioProfile.hpp";
    const std::string header = ec::AudioAnalyzerCore::EmitAudioProfileHeader(prof, inputPath);

    std::ofstream ofs(outPath, std::ios::binary | std::ios::trunc);
    if (!ofs) {
        std::cerr << "[AudioAnalyzer] Failed to write output: " << outPath << "\n";
        return 1;
    }
    ofs << header;
    ofs.close();

    std::cout << "[AudioAnalyzer] Analyzed " << inputPath << " -> " << outPath
              << " | BPM=" << prof.tempo.bpm
              << " | ambRMS=" << prof.ambientRms
              << " | cmbRMS=" << prof.combatRms
              << " | enemyF0=" << prof.enemyVoice.baseF0Hz
              << " | npcF0=" << prof.npcVoice.baseF0Hz
              << " | heroF0=" << prof.heroVoice.baseF0Hz << "\n";
    return 0;
}
