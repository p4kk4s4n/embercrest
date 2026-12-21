#include "story/VengeanceStoryManager.hpp"

#include <algorithm>
#include "core/MathUtils.hpp"

namespace ec {

void VengeanceStoryManager::Init() {
    quests_.clear();
    clues_.clear();
    weaponForgeTier_.fill(1);
    gold_ = 60;
    weaponBlueprints_ = 1;
    potionCharges_ = 3;
    maxPotionCharges_ = 3;
    potionHealAmount_ = 55.0f;
    potionUpgradeLevel_ = 0;
    regionalCampsRevealed_ = false;
    milestone3Fired_ = false;
    milestone6Fired_ = false;
    milestone9Fired_ = false;
    drakeQuestStaged_ = false;
    epilogueTriggered_ = false;
    epilogueDismissed_ = false;

    // 9 Vengeance Clue Relics leading directly to Warlord Malakor & Oakhaven's Avengers
    clues_ = {
        {0, "Scorched Supply Manifest",   "Black-wolf crate manifest stamped near Oakhaven's burned mill.", false},
        {1, "Ashfang Cipher Seal",        "Wax seal bearing the twin-fang wolf crest of the Ashfang Legion.", false},
        {2, "Charred Banner Fragment",    "Crimson war-banner scrap woven with volcanic ember thread.", false},
        {3, "Stolen Forge Ledger",        "Lists iron shipments seized from midland villages for a NE foundry.", false},
        {4, "Captive's Marching Order",   "Orders prisoners marched past the central river stone bridge.", false},
        {5, "Cultist March Map",          "Hex-Pyre route diagram converging on the NE volcanic caldera.", false},
        {6, "Dread-Boar War-Horn Sigil",  "High-rank officer crest carrying Warlord Malakor's muster call.", false},
        {7, "Obsidian Gate Key-Shard",    "Glowing basalt fragment resonating with the Stronghold's outer seal.", false},
        {8, "Malakor's Blood-Oath Scroll","Signed command ordering Oakhaven razed — the final proof of vengeance.", false}
    };

    // 7 Structured Quests (5 core objective loops + 2 triangulation milestone quests)
    auto addQuest = [&](int id,
                        const char* title,
                        const char* desc,
                        const char* giverDlg,
                        const char* turnInDlg,
                        QuestObjectiveKind obj,
                        NpcArchetype giver,
                        bool isStory,
                        int reqCount,
                        int curCount,
                        int xp,
                        int gold,
                        int clueIdx,
                        bool blueprint,
                        QuestStatus status) {
        QuestState q;
        q.id = id;
        q.title = title;
        q.description = desc;
        q.giverDialogue = giverDlg;
        q.turnInDialogue = turnInDlg;
        q.objective = obj;
        q.giverArchetype = giver;
        q.isStoryQuest = isStory;
        q.requiredCount = reqCount;
        q.currentCount = curCount;
        q.rewardXp = xp;
        q.rewardGold = gold;
        q.rewardClueIndex = clueIdx;
        q.rewardBlueprint = blueprint;
        q.isProcedural = false;
        q.villageId = -1;
        q.targetPos = {0.0f, 0.0f, 0.0f};
        q.status = status;
        quests_.push_back(std::move(q));
    };

    addQuest(0, "Clear Nearby Raider Ambush",
             "Clear 1 Ashfang Outer Scout Camp terrorizing the roads near Oakhaven.",
             "Oakhaven burned beneath the wolf banner. Drive off the scout camp nearby and recover whatever orders they carry!",
             "May Oakhaven's embers guide us. This manifest proves the raiders are organized — seek out more clues!",
             QuestObjectiveKind::ClearOuterCamp, NpcArchetype::VillageElder, true, 1, 0, 140, 55, 0, false, QuestStatus::Available);

    addQuest(1, "Reclaim Stolen Forge Ingots",
             "Defeat 2 Ironhide Shield-Brutes guarding stolen village iron.",
             "Ashfang Shield-Brutes took our best iron! Bring heavy strikes or parries to crack their tower shields and bring back my ingots.",
             "Ha! Good steel rings true! Take this Weapon Blueprint — stop by my forge anytime to temper your blade.",
             QuestObjectiveKind::DefeatShieldBrute, NpcArchetype::StoutBlacksmith, false, 2, 0, 180, 85, 3, true, QuestStatus::Available);

    addQuest(2, "Rescue Captive Villagers",
             "Clear 1 Mid-Zone Palisade Outpost to free captive villagers.",
             "Neighbors were dragged toward a timber palisade outpost! Clear the raiders and unlock their cage.",
             "Thank the sunlit meadows, they're safe! One captive hid this scrap of marching orders inside her sleeve.",
             QuestObjectiveKind::ClearMidPalisade, NpcArchetype::MeadowHerbalist, true, 1, 0, 210, 90, 4, false, QuestStatus::Available);

    addQuest(3, "Intercept Cultist Courier",
             "Defeat 1 Hex-Pyre Cultist carrying Ashfang battle dispatches.",
             "My spyglass caught a crimson-robed cultist dashing along the ridge! Dodge their flame pillars and seize the march map.",
             "Brilliant work! Let me mark the Ashfang camps on your realm map so none can hide from us.",
             QuestObjectiveKind::DefeatCultistCourier, NpcArchetype::WayfinderScout, true, 1, 0, 220, 100, 5, false, QuestStatus::Available);

    addQuest(4, "Bounty: Dread-Boar Captain",
             "Defeat 1 Dread-Boar Outrider in the Stronghold perimeter war-camps.",
             "The Guild places a royal bounty on the armored boar captain leading raids from the northern war-camps.",
             "A legend of Sunspire Bastion! Here's your gold, a Blueprint, and the captain's war-horn sigil.",
             QuestObjectiveKind::DefeatDreadBoarCaptain, NpcArchetype::TownGuildmaster, true, 1, 0, 280, 160, 6, true, QuestStatus::Available);

    addQuest(5, "Break the Drake's Chains",
             "Clear 1 Perimeter War-Camp to prepare the Highland Dragon Roost (Unlocks at 6 Clues).",
             "The Ashfang pinned an Ember-Drake near the perimeter crags! Break their war-camp so the drake can answer our whistle.",
             "The skies are opening! The roost is ready — in Phase 6 you shall ride the flame above the Stronghold itself!",
             QuestObjectiveKind::BreakDrakesChains, NpcArchetype::SkyCragDragonKeeper, true, 1, 0, 320, 140, 7, false, QuestStatus::Locked);

    addQuest(6, "Storm Ashfang Stronghold",
             "Defeat Warlord Malakor inside the Ashfang Stronghold Inner Keep (Unlocks at 9 Clues).",
             "All nine clues converge in the Oakhaven Vengeance Sigil! The outer gate seal shatters — bring justice to Warlord Malakor!",
             "Oakhaven is avenged at last! Songs of your party shall echo from Willowbrook to Sky-Crag forever.",
             QuestObjectiveKind::SlayWarlordMalakor, NpcArchetype::VillageElder, true, 1, 0, 800, 400, -1, true, QuestStatus::Locked);
}

QuestState* VengeanceStoryManager::FindQuestById(int questId) {
    for (auto& q : quests_) if (q.id == questId) return &q;
    return nullptr;
}

const QuestState* VengeanceStoryManager::FindQuestById(int questId) const {
    for (const auto& q : quests_) if (q.id == questId) return &q;
    return nullptr;
}

QuestState* VengeanceStoryManager::FindQuestForNpc(const NpcUnit& npc) {
    // Prefer ready-to-turn-in quest matching archetype, then primary quest, then any active/available
    for (auto& q : quests_) {
        if (q.giverArchetype == npc.archetype && q.status == QuestStatus::ReadyToTurnIn) return &q;
    }
    if (npc.primaryQuestId >= 0) {
        if (QuestState* pq = FindQuestById(npc.primaryQuestId)) {
            if (pq->status != QuestStatus::Completed) return pq;
        }
    }
    for (auto& q : quests_) {
        if (q.giverArchetype == npc.archetype && q.status != QuestStatus::Completed && q.status != QuestStatus::Locked) {
            return &q;
        }
    }
    return FindQuestById(npc.primaryQuestId >= 0 ? npc.primaryQuestId : 0);
}

const QuestState* VengeanceStoryManager::FindQuestForNpc(const NpcUnit& npc) const {
    for (const auto& q : quests_) {
        if (q.giverArchetype == npc.archetype && q.status == QuestStatus::ReadyToTurnIn) return &q;
    }
    if (npc.primaryQuestId >= 0) {
        if (const QuestState* pq = FindQuestById(npc.primaryQuestId)) {
            if (pq->status != QuestStatus::Completed) return pq;
        }
    }
    for (const auto& q : quests_) {
        if (q.giverArchetype == npc.archetype && q.status != QuestStatus::Completed && q.status != QuestStatus::Locked) {
            return &q;
        }
    }
    return FindQuestById(npc.primaryQuestId >= 0 ? npc.primaryQuestId : 0);
}

bool VengeanceStoryManager::AcceptQuest(int questId) {
    QuestState* q = FindQuestById(questId);
    if (!q || q->status != QuestStatus::Available) return false;
    q->status = QuestStatus::Active;
    return true;
}

std::string VengeanceStoryManager::TurnInQuest(int questId, int& outXpGranted) {
    outXpGranted = 0;
    QuestState* q = FindQuestById(questId);
    if (!q || q->status != QuestStatus::ReadyToTurnIn) return {};

    q->status = QuestStatus::Completed;
    outXpGranted = q->rewardXp;
    gold_ += q->rewardGold;
    if (q->rewardBlueprint) weaponBlueprints_ += 1;
    if (q->objective == QuestObjectiveKind::BreakDrakesChains) {
        drakeQuestStaged_ = true;
    }

    std::string msg = "COMPLETED: " + q->title + " (+" + std::to_string(q->rewardGold) + "g)";
    if (q->rewardClueIndex >= 0) {
        const std::string cMsg = CollectClue(q->rewardClueIndex);
        if (!cMsg.empty()) msg = cMsg;
    }
    return msg;
}

int VengeanceStoryManager::CollectedClueCount() const {
    int n = 0;
    for (const auto& c : clues_) if (c.collected) ++n;
    return n;
}

std::string VengeanceStoryManager::CheckMilestoneUnlocks() {
    const int n = CollectedClueCount();
    if (n >= 3 && !milestone3Fired_) {
        milestone3Fired_ = true;
        return "3 CLUES: Warlord Malakor Identified! NE Cone Added to Map [M]";
    }
    if (n >= 6 && !milestone6Fired_) {
        milestone6Fired_ = true;
        if (QuestState* dq = FindQuestById(5)) {
            if (dq->status == QuestStatus::Locked) dq->status = QuestStatus::Available;
        }
        return "6 CLUES: Stronghold Pinpointed! Dragon-Keeper Quest Unlocked";
    }
    if (n >= 9 && !milestone9Fired_) {
        milestone9Fired_ = true;
        if (QuestState* mq = FindQuestById(6)) {
            if (mq->status == QuestStatus::Locked) mq->status = QuestStatus::Active;
        }
        return "9 CLUES: VENGEANCE SIGIL FORGED — Stronghold Seal Shattered!";
    }
    return {};
}

std::string VengeanceStoryManager::CollectClue(int clueIdx) {
    if (clueIdx < 0 || clueIdx >= static_cast<int>(clues_.size())) return {};
    auto& c = clues_[static_cast<size_t>(clueIdx)];
    if (c.collected) return {};
    c.collected = true;
    const std::string m = CheckMilestoneUnlocks();
    if (!m.empty()) return m;
    return "CLUE RELIC (" + std::to_string(CollectedClueCount()) + "/9): " + c.name;
}

std::string VengeanceStoryManager::CollectNextUncollectedClue() {
    for (size_t i = 0; i < clues_.size(); ++i) {
        if (!clues_[i].collected) return CollectClue(static_cast<int>(i));
    }
    return {};
}

std::string VengeanceStoryManager::OnEnemyDefeated(AshfangTier tier) {
    std::string toast;
    for (auto& q : quests_) {
        if (q.status != QuestStatus::Active) continue;
        bool match = false;
        if (q.objective == QuestObjectiveKind::DefeatShieldBrute && tier == AshfangTier::IronhideShieldBrute) match = true;
        else if (q.objective == QuestObjectiveKind::DefeatCultistCourier && tier == AshfangTier::HexPyreCultist) match = true;
        else if (q.objective == QuestObjectiveKind::DefeatDreadBoarCaptain && tier == AshfangTier::DreadBoarOutrider) match = true;
        else if (q.objective == QuestObjectiveKind::SlayWarlordMalakor && tier == AshfangTier::WarlordMalakor) match = true;

        if (match) {
            q.currentCount = std::min(q.requiredCount, q.currentCount + 1);
            if (q.currentCount >= q.requiredCount) {
                q.status = QuestStatus::ReadyToTurnIn;
                toast = "QUEST READY: " + q.title + " — Return to " + GetNpcArchetypeName(q.giverArchetype);
            }
        }
    }

    if (tier == AshfangTier::WarlordMalakor) {
        epilogueTriggered_ = true;
        epilogueDismissed_ = false;
        if (QuestState* mq = FindQuestById(6)) mq->status = QuestStatus::Completed;
        toast = "WARLORD MALAKOR VANQUISHED — OAKHAVEN AVENGED!";
    }
    return toast;
}

std::string VengeanceStoryManager::OnCampCleared(CampZone zone) {
    gold_ += (zone == CampZone::PerimeterWarCamp) ? 75 : ((zone == CampZone::MidPalisade) ? 45 : 25);
    std::string toast = CollectNextUncollectedClue();

    for (auto& q : quests_) {
        if (q.status != QuestStatus::Active) continue;
        bool match = false;
        if (q.objective == QuestObjectiveKind::ClearOuterCamp && zone == CampZone::OuterScout) match = true;
        else if (q.objective == QuestObjectiveKind::ClearMidPalisade && zone == CampZone::MidPalisade) match = true;
        else if (q.objective == QuestObjectiveKind::BreakDrakesChains && zone == CampZone::PerimeterWarCamp) match = true;

        if (match) {
            q.currentCount = std::min(q.requiredCount, q.currentCount + 1);
            if (q.currentCount >= q.requiredCount) {
                q.status = QuestStatus::ReadyToTurnIn;
                if (toast.empty()) toast = "QUEST READY: " + q.title + "!";
            }
        }
    }
    return toast;
}

void VengeanceStoryManager::SyncNpcBeacons(NpcManager& npcs) const {
    for (auto& n : npcs.NpcsMutable()) {
        n.beacon = QuestBeacon::None;
        const QuestState* q = FindQuestForNpc(n);
        if (!q) continue;
        if (q->status == QuestStatus::ReadyToTurnIn) n.beacon = QuestBeacon::TurnIn;
        else if (q->status == QuestStatus::Available) n.beacon = q->isStoryQuest ? QuestBeacon::GoldStory : QuestBeacon::SilverSide;
    }
}

int VengeanceStoryManager::GetWeaponForgeTier(WeaponId id) const {
    const size_t idx = static_cast<size_t>(id);
    return (idx < weaponForgeTier_.size()) ? weaponForgeTier_[idx] : 1;
}

float VengeanceStoryManager::GetWeaponForgeDamageMult(WeaponId id) const {
    const int t = GetWeaponForgeTier(id);
    return 1.0f + static_cast<float>(t - 1) * 0.18f;
}

float VengeanceStoryManager::GetWeaponForgePostureMult(WeaponId id) const {
    const int t = GetWeaponForgeTier(id);
    return 1.0f + static_cast<float>(t - 1) * 0.15f;
}

int VengeanceStoryManager::GetForgeUpgradeCostGold(WeaponId id) const {
    return 50 * GetWeaponForgeTier(id);
}

bool VengeanceStoryManager::ForgeUpgradeWeapon(WeaponId id, std::string& outMsg) {
    const size_t idx = static_cast<size_t>(id);
    if (idx >= weaponForgeTier_.size()) { outMsg = "Invalid weapon."; return false; }
    int& tier = weaponForgeTier_[idx];
    if (tier >= 3) { outMsg = "Weapon already forged to Masterwork Tier III!"; return false; }
    const int cost = GetForgeUpgradeCostGold(id);
    if (gold_ < cost) { outMsg = "Need " + std::to_string(cost) + " Gold to forge."; return false; }
    if (weaponBlueprints_ < 1) { outMsg = "Need 1 Weapon Blueprint (earn from quests/bosses)."; return false; }

    gold_ -= cost;
    weaponBlueprints_ -= 1;
    tier += 1;
    outMsg = std::string(GetWeaponDef(id).shortName) + " forged to Tier " + std::to_string(tier) + "!";
    return true;
}

int VengeanceStoryManager::GetPotionUpgradeCostGold() const {
    return 45 + potionUpgradeLevel_ * 35;
}

bool VengeanceStoryManager::UpgradeHealingPotion(std::string& outMsg) {
    if (potionUpgradeLevel_ >= 3) {
        RefillPotions();
        outMsg = "Potion flask maxed — refilled to full!";
        return false;
    }
    const int cost = GetPotionUpgradeCostGold();
    if (gold_ < cost) { outMsg = "Need " + std::to_string(cost) + " Gold to upgrade flask."; return false; }

    gold_ -= cost;
    potionUpgradeLevel_ += 1;
    maxPotionCharges_ += 1;
    potionHealAmount_ += 20.0f;
    potionCharges_ = maxPotionCharges_;
    outMsg = "Healing Flask upgraded (" + std::to_string(maxPotionCharges_) + " charges, " +
             std::to_string(static_cast<int>(potionHealAmount_)) + " HP)!";
    return true;
}

bool VengeanceStoryManager::RevealRegionalCamps(std::string& outMsg) {
    if (regionalCampsRevealed_) {
        outMsg = "All Ashfang camps are already marked on your Map [M].";
        return false;
    }
    regionalCampsRevealed_ = true;
    outMsg = "All Ashfang encampments revealed on Map [M]!";
    return true;
}

bool VengeanceStoryManager::DrinkHealingPotion(float& heroHp, float heroMaxHp) {
    if (potionCharges_ <= 0 || heroHp >= heroMaxHp - 0.5f) return false;
    potionCharges_ -= 1;
    heroHp = std::min(heroMaxHp, heroHp + potionHealAmount_);
    return true;
}

int VengeanceStoryManager::NextProceduralQuestId() const {
    int maxId = 6;
    for (const auto& q : quests_) maxId = std::max(maxId, q.id);
    return maxId + 1;
}

int VengeanceStoryManager::AddProceduralQuest(const QuestState& q) {
    QuestState copy = q;
    if (copy.id < 0) copy.id = NextProceduralQuestId();
    copy.isProcedural = true;
    quests_.push_back(copy);
    return copy.id;
}

uint16_t VengeanceStoryManager::GetClueMask() const {
    uint16_t mask = 0;
    for (size_t i = 0; i < clues_.size() && i < 16; ++i) {
        if (clues_[i].collected) mask |= static_cast<uint16_t>(1u << i);
    }
    return mask;
}

void VengeanceStoryManager::RestoreFromSave(int gold, int blueprints, int potionLvl, int potionCharges,
                                            const std::array<int, WEAPON_COUNT>& forgeTiers,
                                            uint16_t clueMask, bool campsRevealed, bool epilogue,
                                            const std::vector<QuestState>& savedQuests) {
    gold_ = gold;
    weaponBlueprints_ = blueprints;
    potionUpgradeLevel_ = std::clamp(potionLvl, 0, 3);
    maxPotionCharges_ = 3 + potionUpgradeLevel_;
    potionHealAmount_ = 55.0f + static_cast<float>(potionUpgradeLevel_) * 20.0f;
    potionCharges_ = std::clamp(potionCharges, 0, maxPotionCharges_);
    weaponForgeTier_ = forgeTiers;
    regionalCampsRevealed_ = campsRevealed;
    epilogueTriggered_ = epilogue;
    for (size_t i = 0; i < clues_.size() && i < 16; ++i) {
        clues_[i].collected = ((clueMask & (1u << i)) != 0);
    }
    milestone3Fired_ = (CollectedClueCount() >= 3);
    milestone6Fired_ = (CollectedClueCount() >= 6);
    milestone9Fired_ = (CollectedClueCount() >= 9);
    if (!savedQuests.empty()) quests_ = savedQuests;
}

} // namespace ec
