#include "entities/NPCQuestGiver.hpp"

#include <cmath>
#include "core/Config.hpp"

namespace ec {

const char* GetNpcArchetypeName(NpcArchetype arch) {
    switch (arch) {
        case NpcArchetype::VillageElder:        return "Village Elder";
        case NpcArchetype::StoutBlacksmith:     return "Stout Blacksmith";
        case NpcArchetype::WayfinderScout:      return "Wayfinder Scout";
        case NpcArchetype::MeadowHerbalist:     return "Meadow Herbalist";
        case NpcArchetype::TownGuildmaster:     return "Town Guildmaster";
        case NpcArchetype::SkyCragDragonKeeper: return "Dragon-Keeper";
        default:                                return "Villager";
    }
}

void NpcManager::AddNpc(const WorldGen& world, NpcArchetype arch, const char* name, const char* title,
                        int settlementId, float x, float z, float yaw, int primaryQuestId) {
    NpcUnit u;
    u.id = nextId_++;
    u.archetype = arch;
    u.name = name;
    u.title = title;
    u.settlementId = settlementId;
    u.pos = {x, world.SampleHeight(x, z), z};
    u.yaw = yaw;
    u.primaryQuestId = primaryQuestId;
    u.beacon = QuestBeacon::None;
    u.rig.SetAnimState(ChibiAnimState::Idle);
    u.rig.EvaluatePose(u.pos, 0.0f);
    npcs_.push_back(std::move(u));
}

void NpcManager::BuildLayout(const WorldGen& world, const SettlementBuilder& settlements) {
    npcs_.clear();
    nextId_ = 1;

    // Elder Rowan right by the twilight campfire at Oakhaven Ruins (SW)
    AddNpc(world, NpcArchetype::VillageElder, "Elder Rowan", "Survivor of Oakhaven",
           -1, OAKHAVEN_WORLD_X - 4.2f, OAKHAVEN_WORLD_Z + 1.8f, 0.9f, 0);

    // Populate all 9 villages across 3 tiers with appropriate chibi NPC archetypes
    static const char* kElderNames[5]  = {"Elder Maren", "Elder Bram", "Elder Lin", "Elder Torin", "Elder Vesper"};
    static const char* kSmithNames[4]  = {"Borin Ironfist", "Tamsin Forgehand", "Garrik Anvil", "Hilda Emberstrike"};
    static const char* kScoutNames[6]  = {"Pip Wayfinder", "Nora Compass", "Finn Trailmark", "Sera Farlook", "Kip Mapwise", "Wren Ridgeline"};
    static const char* kHerbNames[6]   = {"Daisy Fern", "Clara Mossleaf", "Poppy Bloom", "Willow Sage", "Iris Dewdrop", "Hazel Root"};

    int eIdx = 0, sIdx = 0, scIdx = 0, hIdx = 0;

    for (const auto& s : settlements.Settlements()) {
        const float cx = s.center.x;
        const float cz = s.center.z;

        switch (s.tier) {
            case SettlementTier::SmallHamlet:
                AddNpc(world, NpcArchetype::VillageElder, kElderNames[eIdx++ % 5], "Hamlet Elder",
                       s.id, cx + 3.2f, cz + 4.5f, -0.4f, 0);
                if (s.id % 2 == 0) {
                    AddNpc(world, NpcArchetype::MeadowHerbalist, kHerbNames[hIdx++ % 6], "Apothecary",
                           s.id, cx - 5.8f, cz + 3.6f, 0.7f, -1);
                } else {
                    AddNpc(world, NpcArchetype::WayfinderScout, kScoutNames[scIdx++ % 6], "Cartographer",
                           s.id, cx - 5.8f, cz + 3.6f, 0.7f, 3);
                }
                break;

            case SettlementTier::MediumMarket:
                AddNpc(world, NpcArchetype::StoutBlacksmith, kSmithNames[sIdx++ % 4], "Master Blacksmith",
                       s.id, cx + 13.0f, cz - 2.5f, -1.2f, 1);
                AddNpc(world, NpcArchetype::WayfinderScout, kScoutNames[scIdx++ % 6], "Cartographer",
                       s.id, cx - 6.0f, cz + 11.5f, 0.25f, 3);
                AddNpc(world, NpcArchetype::MeadowHerbalist, kHerbNames[hIdx++ % 6], "Apothecary",
                       s.id, cx + 4.5f, cz + 11.0f, -0.25f, 2);
                break;

            case SettlementTier::WalledBastion:
                AddNpc(world, NpcArchetype::TownGuildmaster, "Lord Aldric", "Town Guildmaster",
                       s.id, cx, cz - 8.5f, 0.0f, 4);
                AddNpc(world, NpcArchetype::StoutBlacksmith, kSmithNames[sIdx++ % 4], "Bastion Forgemaster",
                       s.id, cx + 18.0f, cz - 2.0f, -1.4f, 1);
                AddNpc(world, NpcArchetype::WayfinderScout, kScoutNames[scIdx++ % 6], "Guild Cartographer",
                       s.id, cx - 8.0f, cz + 8.0f, 0.4f, 3);
                break;

            case SettlementTier::SkyCragSanctuary:
                AddNpc(world, NpcArchetype::SkyCragDragonKeeper, "Kaelen Skyward", "Dragon-Keeper",
                       s.id, cx, cz - 4.0f, 0.0f, 5);
                AddNpc(world, NpcArchetype::VillageElder, kElderNames[eIdx++ % 5], "Highland Sage",
                       s.id, cx - 9.0f, cz + 11.0f, 0.5f, 6);
                AddNpc(world, NpcArchetype::MeadowHerbalist, kHerbNames[hIdx++ % 6], "Sky Apothecary",
                       s.id, cx + 9.0f, cz + 11.0f, -0.5f, -1);
                break;
        }
    }
}

void NpcManager::Update(Vector3 playerPos, float globalTime, float dt) {
    for (auto& u : npcs_) {
        const float d = Dist2D(playerPos.x, playerPos.z, u.pos.x, u.pos.z);
        if (d > BUILDING_DRAW_DIST) continue;
        float desiredYaw = u.yaw;
        if (d < 9.0f) {
            desiredYaw = std::atan2(playerPos.x - u.pos.x, playerPos.z - u.pos.z);
        }
        u.yaw = LerpAngle(u.yaw, desiredYaw, ClampF(dt * 4.5f, 0.0f, 1.0f));
        u.rig.UpdateTimers(dt, 0.0f, u.yaw, ChibiAnimState::Idle);
        u.rig.EvaluatePose(u.pos, globalTime);
    }
}

const NpcUnit* NpcManager::FindNearestInteractable(Vector3 playerPos, float maxDist) const {
    const NpcUnit* best = nullptr;
    float bestD = maxDist;
    for (const auto& u : npcs_) {
        const float d = Dist2D(playerPos.x, playerPos.z, u.pos.x, u.pos.z);
        if (d < bestD) {
            bestD = d;
            best = &u;
        }
    }
    return best;
}

NpcUnit* NpcManager::FindById(int id) {
    for (auto& u : npcs_) if (u.id == id) return &u;
    return nullptr;
}

const NpcUnit* NpcManager::FindById(int id) const {
    for (const auto& u : npcs_) if (u.id == id) return &u;
    return nullptr;
}

} // namespace ec
