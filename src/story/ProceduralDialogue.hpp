#pragma once

#include <cstdint>
#include <deque>
#include <string>
#include <unordered_map>
#include <vector>
#include "raylib.h"
#include "core/MathUtils.hpp"
#include "entities/EnemyAI.hpp"
#include "entities/NPCQuestGiver.hpp"
#include "story/VengeanceStoryManager.hpp"
#include "world/CampBuilder.hpp"
#include "world/SettlementBuilder.hpp"

namespace ec {

enum class HeroBarkTrigger : uint8_t {
    SteepClimb = 0,
    LongTravelHunger,
    AshfangFire,
    TimedParryRiposte,
    LowHpPanic,
    HorseMountRelief,
    DrakeLaunch,
    Count
};

enum class EnemyBarkTrigger : uint8_t {
    Aggro = 0,
    BoarCharge,
    ShieldBash,
    CultistSpell,
    LowHpDesperation,
    MalakorPhase2,
    Count
};

enum class VoiceRegisterKind : uint8_t {
    Hero = 0,
    Npc,
    Enemy
};

struct ActiveBark {
    std::string speaker;
    std::string text;
    Vector3 worldPos{0.0f, 0.0f, 0.0f};
    VoiceRegisterKind reg = VoiceRegisterKind::Hero;
    float age = 0.0f;
    float duration = 3.2f;
    bool isHero = true;
};

// Weighted grammar + {slot} expansion engine with ring-buffer anti-repetition memory
// driving witty hero barks, tier-scaled enemy callouts, NPC greetings & modular side quests.
class ProceduralDialogueEngine {
public:
    explicit ProceduralDialogueEngine(uint64_t seed = 0xD1A106E2026ULL);

    void Seed(uint64_t seed) { rng_.Seed(seed); }

    std::string GenerateHeroBark(HeroBarkTrigger trigger, const std::string& weaponName = "blade");
    std::string GenerateEnemyBark(AshfangTier tier, EnemyBarkTrigger trigger);
    std::string GenerateNpcGreeting(NpcArchetype arch, const std::string& villageName);

    // Modular procedural side-quest factory tied directly to the 4 km world graph
    QuestState GenerateProceduralVillageQuest(int questId,
                                              NpcArchetype arch,
                                              const Settlement& village,
                                              const std::vector<EnemyCamp>& camps);

    // Live floating chibi speech bubbles + bottom subtitle ticker
    void PushWorldBark(const std::string& speaker, const std::string& text, Vector3 pos,
                       VoiceRegisterKind reg, bool isHero, float duration = 3.2f);
    void Update(float dt);
    const std::vector<ActiveBark>& ActiveBarks() const { return activeBarks_; }
    const ActiveBark* LatestSubtitle() const;
    float HeroBarkCooldown() const { return heroBarkCooldown_; }
    void SetHeroBarkCooldown(float s) { heroBarkCooldown_ = s; }

private:
    std::string PickUnique(const std::string& key, const std::vector<std::string>& pool);
    std::string ExpandSlots(const std::string& tmpl,
                            const std::string& weapon,
                            const std::string& landmark,
                            const std::string& direction);

    Rng rng_;
    std::unordered_map<std::string, std::deque<size_t>> recentHistory_;
    std::vector<ActiveBark> activeBarks_;
    float heroBarkCooldown_ = 0.0f;
};

} // namespace ec
