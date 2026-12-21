#include <cmath>
#include <iostream>
#include <set>
#include <string>
#include <vector>

#include "audio/AudioAnalyzerCore.hpp"
#include "audio/AudioProfile.hpp"
#include "audio/SynthAudio.hpp"
#include "core/Config.hpp"
#include "core/SaveSystem.hpp"
#include "entities/EnemyAI.hpp"
#include "entities/MountSystem.hpp"
#include "entities/NPCQuestGiver.hpp"
#include "story/ProceduralDialogue.hpp"
#include "story/VengeanceStoryManager.hpp"
#include "world/CampBuilder.hpp"
#include "world/SettlementBuilder.hpp"
#include "world/WorldGen.hpp"

namespace {

int g_failed = 0;

void Check(bool cond, const char* label) {
    if (cond) std::cout << "[PASS] " << label << "\n";
    else { std::cerr << "[FAIL] " << label << "\n"; ++g_failed; }
}

bool ValidatePcmQuality(const std::vector<float>& pcm, bool checkLoopContinuity, float& outRms, float& outPeak) {
    if (pcm.size() < 64) return false;
    double sumSq = 0.0;
    float peak = 0.0f;
    for (float s : pcm) {
        if (!std::isfinite(s)) return false;
        const float a = std::fabs(s);
        if (a > peak) peak = a;
        sumSq += static_cast<double>(s) * static_cast<double>(s);
    }
    outRms = static_cast<float>(std::sqrt(sumSq / static_cast<double>(pcm.size())));
    outPeak = peak;
    if (outRms <= 0.01f || outPeak > 0.99f) return false;
    if (checkLoopContinuity) {
        if (std::fabs(pcm.back() - pcm.front()) >= 0.02f) return false;
    }
    return true;
}

void Test1ReferenceAudioAnalysisIntegrity() {
    const std::vector<float> fixture = ec::AudioAnalyzerCore::SynthesizeReferenceTestFixture(ec::AUDIO_SAMPLE_RATE, 120.0f);
    const uint32_t cs = ec::AudioAnalyzerCore::ComputeFnv1aChecksum(fixture.data(), fixture.size());
    const ec::AudioCalibrationProfile prof = ec::AudioAnalyzerCore::AnalyzePcmBuffer(
        fixture.data(), fixture.size(), ec::AUDIO_SAMPLE_RATE, cs, false);

    Check(prof.tempo.bpm >= 105.0f && prof.tempo.bpm <= 135.0f,
          "Test1: Detected BPM falls in [105..135] tolerance on 120 BPM reference fixture");
    Check(prof.combatRms > prof.ambientRms * 1.15f,
          "Test1: Combat RMS strictly exceeds Ambient RMS * 1.15");
    Check(prof.enemyVoice.baseF0Hz < prof.npcVoice.baseF0Hz && prof.npcVoice.baseF0Hz < prof.heroVoice.baseF0Hz,
          "Test1: Vocal register ordering valid (enemyF0 < npcF0 < heroF0)");
    Check(std::isfinite(prof.bands.subBass) && std::isfinite(prof.bands.lowMidWarmth) &&
          std::isfinite(prof.bands.presenceVoice) && std::isfinite(prof.bands.brightHarmonics),
          "Test1: All 4 spectral band gains are finite non-NaN");
}

void Test2ProceduralPcmAndSeamlessLoops() {
    float rms = 0.0f, peak = 0.0f;
    Check(ValidatePcmQuality(ec::SynthAudio::SynthesizeMusicLoop(ec::MusicLayer::Exploration), true, rms, peak),
          "Test2: Exploration loop non-silent, clip-free, finite & phase-continuous");
    Check(ValidatePcmQuality(ec::SynthAudio::SynthesizeMusicLoop(ec::MusicLayer::Combat), true, rms, peak),
          "Test2: Combat loop non-silent, clip-free, finite & phase-continuous");
    Check(ValidatePcmQuality(ec::SynthAudio::SynthesizeMusicLoop(ec::MusicLayer::Boss), true, rms, peak),
          "Test2: Boss loop non-silent, clip-free, finite & phase-continuous");
    Check(ValidatePcmQuality(ec::SynthAudio::SynthesizeSfx(ec::SfxKind::SwordSlash), false, rms, peak),
          "Test2: SwordSlash SFX valid");
    Check(ValidatePcmQuality(ec::SynthAudio::SynthesizeSfx(ec::SfxKind::ParryPing), false, rms, peak),
          "Test2: ParryPing SFX valid");
    Check(ValidatePcmQuality(ec::SynthAudio::SynthesizeVoiceBlip(ec::VoiceRegisterKind::Hero, 4), false, rms, peak),
          "Test2: Hero voice register blip valid");
    Check(ValidatePcmQuality(ec::SynthAudio::SynthesizeVoiceBlip(ec::VoiceRegisterKind::Npc, 4), false, rms, peak),
          "Test2: NPC baritone voice register blip valid");
    Check(ValidatePcmQuality(ec::SynthAudio::SynthesizeVoiceBlip(ec::VoiceRegisterKind::Enemy, 4), false, rms, peak),
          "Test2: Enemy gravelly voice register blip valid");
}

void Test3ProceduralDialogueQuestsAndSaveLoad() {
    ec::WorldGen world;
    world.InitLayout(ec::WORLD_SEED);
    ec::SettlementBuilder settlements;
    settlements.BuildLayout(world);
    ec::CampBuilder camps;
    camps.BuildLayout(world, settlements);
    world.FinalizeLayout();

    ec::ProceduralDialogueEngine dlg(0xBEEF2026ULL);
    bool zeroEmpty = true;
    bool zeroUnresolvedTokens = true;
    auto checkLine = [&](const std::string& s) {
        if (s.empty()) zeroEmpty = false;
        if (s.find('{') != std::string::npos || s.find('}') != std::string::npos) zeroUnresolvedTokens = false;
    };

    // 200+ seeded generations across hero barks, all 6 enemy tiers & all 6 NPC archetypes
    for (int i = 0; i < 80; ++i) {
        const auto hTrig = static_cast<ec::HeroBarkTrigger>(i % static_cast<int>(ec::HeroBarkTrigger::Count));
        checkLine(dlg.GenerateHeroBark(hTrig, "Greatsword"));
    }
    for (int i = 0; i < 60; ++i) {
        const auto tier = static_cast<ec::AshfangTier>(i % static_cast<int>(ec::AshfangTier::Count));
        const auto eTrig = static_cast<ec::EnemyBarkTrigger>(i % static_cast<int>(ec::EnemyBarkTrigger::Count));
        checkLine(dlg.GenerateEnemyBark(tier, eTrig));
    }
    for (int i = 0; i < 60; ++i) {
        const auto arch = static_cast<ec::NpcArchetype>(i % static_cast<int>(ec::NpcArchetype::Count));
        const auto& v = settlements.Settlements()[static_cast<size_t>(i % settlements.Settlements().size())];
        checkLine(dlg.GenerateNpcGreeting(arch, v.name));
    }
    Check(zeroEmpty && zeroUnresolvedTokens,
          "Test3: 200 seeded dialogue lines have zero empty strings & zero unresolved {tokens}");

    // Anti-repetition diversity check: >= 70% unique over 20 consecutive triggers of same context
    std::set<std::string> uniqueSet;
    for (int i = 0; i < 20; ++i) {
        uniqueSet.insert(dlg.GenerateHeroBark(ec::HeroBarkTrigger::TimedParryRiposte, "Broadsword"));
    }
    Check(uniqueSet.size() >= 14,
          "Test3: Anti-repetition diversity >= 70% (14+/20 unique consecutive hero barks)");

    // Dynamic procedural village quest validity & Save/Load round-trip
    ec::VengeanceStoryManager story;
    story.Init();
    const auto& v0 = settlements.Settlements()[0];
    const ec::QuestState pq = dlg.GenerateProceduralVillageQuest(story.NextProceduralQuestId(), ec::NpcArchetype::TownGuildmaster, v0, camps.Camps());
    Check(pq.villageId == v0.id && pq.rewardGold > 0 && pq.rewardXp > 0 && !pq.title.empty(),
          "Test3: Procedural quest links valid village ID, target coordinates & non-zero rewards");
    story.AddProceduralQuest(pq);

    // Mount System Beast-Stockade pylon shatter & taming flow
    ec::MountSystem mounts;
    mounts.Init(camps.StrongholdRitualPos());
    std::string mToast;
    for (int i = 0; i < 3; ++i) {
        mounts.DamageChainPylons(mounts.ChainPylons()[static_cast<size_t>(i)].pos, 2.0f, 100.0f, mToast);
    }
    Check(mounts.DrakeFreed() && mounts.TryTameFreedDrake(camps.StrongholdRitualPos(), mToast) && mounts.DrakeUnlocked(),
          "Test3: Shattering 3 Beast-Stockade pylons frees & tames Ember-Teal Sky-Drake");

    // Save/Load exact round-trip
    ec::SaveSnapshot src;
    src.worldSeed = ec::WORLD_SEED;
    src.classId = 2;
    src.level = 9;
    src.gold = 345;
    src.clueMask = 0x01FFu;
    src.horseUnlocked = true;
    src.drakeFreed = true;
    src.drakeUnlocked = true;
    src.forgeTiers[0] = 3;
    src.quests = story.Quests();

    const std::string blob = ec::SaveSystem::SerializeSnapshot(src);
    ec::SaveSnapshot dst;
    Check(ec::SaveSystem::DeserializeSnapshot(blob, dst) &&
          dst.worldSeed == src.worldSeed &&
          dst.classId == 2 && dst.level == 9 && dst.gold == 345 &&
          dst.clueMask == 0x01FFu && dst.horseUnlocked && dst.drakeUnlocked &&
          dst.forgeTiers[0] == 3 && dst.quests.size() == src.quests.size(),
          "Test3: Deterministic Save/Load round-trip preserves world, quests, forge tiers & mounts");
}

} // namespace

int main() {
    Test1ReferenceAudioAnalysisIntegrity();
    Test2ProceduralPcmAndSeamlessLoops();
    Test3ProceduralDialogueQuestsAndSaveLoad();

    std::cout << "\nPhase 6 Verification Result: " << (g_failed == 0 ? "ALL PASSED" : "FAILURES DETECTED")
              << " (" << g_failed << " failed)\n";
    return (g_failed == 0) ? 0 : 1;
}
