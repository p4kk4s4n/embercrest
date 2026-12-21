#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>
#include "raylib.h"
#include "combat/WeaponCatalog.hpp"
#include "core/Config.hpp"
#include "story/VengeanceStoryManager.hpp"

namespace ec {

struct SaveSnapshot {
    uint64_t worldSeed = WORLD_SEED;
    int classId = 0;
    int level = 1;
    int xp = 0;
    int skillPoints = 2;
    Vector3 playerPos{OAKHAVEN_WORLD_X, 2.5f, OAKHAVEN_WORLD_Z + 6.0f};
    int equippedWeaponId = 0;
    uint32_t skillTreeMask = 0;
    int gold = 60;
    int blueprints = 1;
    int potionUpgradeLevel = 0;
    int potionCharges = 3;
    std::array<int, WEAPON_COUNT> forgeTiers{1, 1, 1, 1, 1, 1, 1, 1, 1};
    uint16_t clueMask = 0;
    bool regionalCampsRevealed = false;
    bool horseUnlocked = false;
    bool drakeFreed = false;
    bool drakeUnlocked = false;
    bool strongholdGateOpen = false;
    bool epilogueTriggered = false;
    std::vector<QuestState> quests;
};

namespace SaveSystem {

std::string SerializeSnapshot(const SaveSnapshot& snap);
bool DeserializeSnapshot(const std::string& text, SaveSnapshot& outSnap);

bool WriteSaveFile(const std::string& path, const SaveSnapshot& snap);
bool ReadSaveFile(const std::string& path, SaveSnapshot& outSnap);

} // namespace SaveSystem

} // namespace ec
