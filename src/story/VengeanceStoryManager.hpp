#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>
#include "combat/WeaponCatalog.hpp"
#include "entities/EnemyAI.hpp"
#include "entities/NPCQuestGiver.hpp"
#include "world/CampBuilder.hpp"

namespace ec {

enum class QuestObjectiveKind : uint8_t {
    ClearOuterCamp = 0,
    DefeatShieldBrute,
    ClearMidPalisade,
    DefeatCultistCourier,
    DefeatDreadBoarCaptain,
    BreakDrakesChains,
    SlayWarlordMalakor
};

enum class QuestStatus : uint8_t {
    Locked = 0,
    Available,
    Active,
    ReadyToTurnIn,
    Completed
};

struct QuestState {
    int id = 0;
    std::string title;
    std::string description;
    std::string giverDialogue;
    std::string turnInDialogue;
    QuestObjectiveKind objective = QuestObjectiveKind::ClearOuterCamp;
    NpcArchetype giverArchetype = NpcArchetype::VillageElder;
    bool isStoryQuest = true;
    int requiredCount = 1;
    int currentCount = 0;
    int rewardXp = 120;
    int rewardGold = 55;
    int rewardClueIndex = -1; // 0..8
    bool rewardBlueprint = false;
    bool isProcedural = false;
    int villageId = -1;
    Vector3 targetPos{0.0f, 0.0f, 0.0f};
    QuestStatus status = QuestStatus::Available;
};

struct ClueRelic {
    int id = 0;
    std::string name;
    std::string detail;
    bool collected = false;
};

class VengeanceStoryManager {
public:
    void Init();

    // Quest lifecycle
    bool AcceptQuest(int questId);
    std::string TurnInQuest(int questId, int& outXpGranted);
    QuestState* FindQuestForNpc(const NpcUnit& npc);
    const QuestState* FindQuestForNpc(const NpcUnit& npc) const;
    QuestState* FindQuestById(int questId);
    const QuestState* FindQuestById(int questId) const;

    // Gameplay event hooks
    std::string OnEnemyDefeated(AshfangTier tier);
    std::string OnCampCleared(CampZone zone);

    // Sync floating overhead ! / ? beacons on every NPC in the world
    void SyncNpcBeacons(NpcManager& npcs) const;

    // Clue triangulation milestones (3 = NE sector cone, 6 = pinpoint + Drake quest, 9 = break Stronghold seal)
    std::string CollectClue(int clueIdx);
    std::string CollectNextUncollectedClue();
    int CollectedClueCount() const;
    bool HasTriangulationCone() const { return CollectedClueCount() >= 3; }
    bool IsStrongholdPinpointed() const { return CollectedClueCount() >= 6; }
    bool IsStrongholdSealBroken() const { return CollectedClueCount() >= 9; }

    // NPC Services (Blacksmith Forging, Herbalist Potion Upgrades, Wayfinder Map Reveal)
    bool ForgeUpgradeWeapon(WeaponId id, std::string& outMsg);
    bool UpgradeHealingPotion(std::string& outMsg);
    bool RevealRegionalCamps(std::string& outMsg);
    bool DrinkHealingPotion(float& heroHp, float heroMaxHp);
    void RefillPotions() { potionCharges_ = maxPotionCharges_; }

    int GetWeaponForgeTier(WeaponId id) const;
    float GetWeaponForgeDamageMult(WeaponId id) const;
    float GetWeaponForgePostureMult(WeaponId id) const;
    int GetForgeUpgradeCostGold(WeaponId id) const;
    int GetPotionUpgradeCostGold() const;

    // Getters
    const std::vector<QuestState>& Quests() const { return quests_; }
    const std::vector<ClueRelic>& Clues() const   { return clues_; }
    int Gold() const { return gold_; }
    int WeaponBlueprints() const { return weaponBlueprints_; }
    int PotionCharges() const { return potionCharges_; }
    int MaxPotionCharges() const { return maxPotionCharges_; }
    float PotionHealAmount() const { return potionHealAmount_; }
    int PotionUpgradeLevel() const { return potionUpgradeLevel_; }
    bool RegionalCampsRevealed() const { return regionalCampsRevealed_; }
    bool DrakeQuestStaged() const { return drakeQuestStaged_; }
    bool EpilogueTriggered() const { return epilogueTriggered_; }
    bool EpilogueDismissed() const { return epilogueDismissed_; }
    void DismissEpilogue() { epilogueDismissed_ = true; }

    // Procedural dynamic side-quest hooks
    int AddProceduralQuest(const QuestState& q);
    int NextProceduralQuestId() const;

    // Save/Load snapshot helpers
    void RestoreFromSave(int gold, int blueprints, int potionLvl, int potionCharges,
                         const std::array<int, WEAPON_COUNT>& forgeTiers,
                         uint16_t clueMask, bool campsRevealed, bool epilogue,
                         const std::vector<QuestState>& savedQuests);
    uint16_t GetClueMask() const;
    const std::array<int, WEAPON_COUNT>& GetForgeTiers() const { return weaponForgeTier_; }

    void AddGold(int amount) { gold_ += amount; }
    void AddBlueprints(int count) { weaponBlueprints_ += count; }

private:
    std::string CheckMilestoneUnlocks();

    std::vector<QuestState> quests_;
    std::vector<ClueRelic> clues_;

    int gold_ = 60;
    int weaponBlueprints_ = 1;
    std::array<int, WEAPON_COUNT> weaponForgeTier_{};

    int potionCharges_ = 3;
    int maxPotionCharges_ = 3;
    float potionHealAmount_ = 55.0f;
    int potionUpgradeLevel_ = 0;

    bool regionalCampsRevealed_ = false;
    bool milestone3Fired_ = false;
    bool milestone6Fired_ = false;
    bool milestone9Fired_ = false;
    bool drakeQuestStaged_ = false;
    bool epilogueTriggered_ = false;
    bool epilogueDismissed_ = false;
};

} // namespace ec
