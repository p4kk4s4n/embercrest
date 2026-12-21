#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>
#include "audio/AudioProfile.hpp"

namespace ec {

// Pure C++20 DSP reference audio analyzer core (zero raylib dependency; shared by CLI tool & CTest)
namespace AudioAnalyzerCore {

uint32_t ComputeFnv1aChecksum(const float* samples, size_t count);

// Extracts tempo/BPM, ambient vs combat RMS, 4-band FFT timbre, transient SFX envelopes,
// and 3 distinct vocal F0 registers across 50ms sliding windows (25ms hop).
AudioCalibrationProfile AnalyzePcmBuffer(const float* monoSamples,
                                         size_t sampleCount,
                                         int sampleRate,
                                         uint32_t checksum,
                                         bool fromFile);

// Generates a valid C++20 header matching src/audio/AudioProfile.hpp
std::string EmitAudioProfileHeader(const AudioCalibrationProfile& profile,
                                   const std::string& sourceLabel);

// Synthesizes a 6-second known-BPM reference test fixture (low-energy ambient half +
// high-energy rhythmic combat half + voiced pitch bands) for headless CTest verification.
std::vector<float> SynthesizeReferenceTestFixture(int sampleRate = 22050, float bpm = 120.0f);

} // namespace AudioAnalyzerCore

} // namespace ec
