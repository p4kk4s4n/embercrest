#pragma once

#include <cstdint>
#include <string>
#include <vector>
#include "raylib.h"
#include "core/MathUtils.hpp"
#include "render/ChibiRig.hpp"
#include "world/SettlementBuilder.hpp"
#include "world/WorldGen.hpp"

namespace ec {

enum class NpcArchetype : uint8_t {
    VillageElder = 0,    // Oakhaven Ruins & Hamlets: lantern staff, scroll, story/clue quests
    StoutBlacksmith,     // Market Villages & Bastion: goggles, apron, hammer, molten horseshoe (Weapon Forge)
    WayfinderScout,      // Hamlets & Market Villages: feathered cap, spyglass, map satchel (Reveal Camps)
    MeadowHerbalist,     // Hamlets, Markets & Sky-Crag: flower braid, herb basket, green flask (Potion Upgrade)
    TownGuildmaster,     // Sunspire Bastion: velvet beret, ledger & coin pouch (Elite Bounty Contracts)
    SkyCragDragonKeeper, // Sky-Crag Sanctuary: wind-goggles, whistle & saddle (Dragon Taming Quest)
    Count
};

enum class QuestBeacon : uint8_t {
    None = 0,
    GoldStory,
    SilverSide,
    TurnIn
};

struct NpcUnit {
    int id = 0;
    NpcArchetype archetype = NpcArchetype::VillageElder;
    std::string name;
    std::string title;
    int settlementId = -1; // -1 = Oakhaven Ruins
    Vector3 pos{0.0f, 0.0f, 0.0f};
    float yaw = 0.0f;
    int primaryQuestId = -1;
    QuestBeacon beacon = QuestBeacon::None;
    ChibiRigState rig{};
};

const char* GetNpcArchetypeName(NpcArchetype arch);

class NpcManager {
public:
    void BuildLayout(const WorldGen& world, const SettlementBuilder& settlements);
    void Update(Vector3 playerPos, float globalTime, float dt);

    const NpcUnit* FindNearestInteractable(Vector3 playerPos, float maxDist = 5.5f) const;
    NpcUnit* FindById(int id);
    const NpcUnit* FindById(int id) const;

    const std::vector<NpcUnit>& Npcs() const { return npcs_; }
    std::vector<NpcUnit>& NpcsMutable()      { return npcs_; }

private:
    void AddNpc(const WorldGen& world, NpcArchetype arch, const char* name, const char* title,
                int settlementId, float x, float z, float yaw, int primaryQuestId);

    std::vector<NpcUnit> npcs_;
    int nextId_ = 1;
};

} // namespace ec
