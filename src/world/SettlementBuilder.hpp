#pragma once

#include <cstdint>
#include <string>
#include <vector>
#include "raylib.h"
#include "core/MathUtils.hpp"
#include "render/CameraRig.hpp"
#include "render/ShaderPipeline.hpp"
#include "world/WorldGen.hpp"

namespace ec {

enum class SettlementTier : uint8_t {
    SmallHamlet = 0,     // 3-4 cottages, campfire, paddock, well
    MediumMarket,        // 7-9 buildings incl. Blacksmith Forge, Watchtower, Stables
    WalledBastion,       // 12+ structures, stone walls, gatehouse, Guild Plaza
    SkyCragSanctuary     // 12+ highland structures + circular Dragon Roost platform
};

enum class BuildingKind : uint8_t {
    Cottage = 0,
    Longhouse,
    BlacksmithForge,
    Watchtower,
    Stables,
    MarketStall,
    Well,
    StoneWallSeg,
    Gatehouse,
    GuildHall,
    DragonRoost,
    Campfire,
    PaddockFence,
    Banner,
    // Camp & Ashfang Stronghold architectural modules (shared cleanly)
    WarTent,
    PalisadeWall,
    SpikedBarricade,
    TrainingDummy,
    Brazier,
    LootChest,
    ObsidianWall,
    ObsidianTower,
    SealedRuneGate,
    LavaBridge,
    WarForgeFoundry,
    RitualMonolith,
    RitualLavaPit,
    KeepGatehouse,
    KeepSpire,
    ThroneChair,
    CragPeak,
    LavaWaterfall,
    StoneStairs,
    Count
};

struct BuildingInstance {
    Vector3 pos{0.0f, 0.0f, 0.0f};
    float yaw = 0.0f;
    float scale = 1.0f;
    BuildingKind kind = BuildingKind::Cottage;
    Color tint = WHITE;
};

struct Settlement {
    int id = 0;
    std::string name;
    SettlementTier tier = SettlementTier::SmallHamlet;
    Vector3 center{0.0f, 0.0f, 0.0f};
    float radius = 36.0f;
    bool discovered = false;
    std::vector<BuildingInstance> buildings;
    std::vector<ColliderAABB> colliders;
};

class SettlementBuilder {
public:
    // Pure CPU layout + registers plateaus & connecting Catmull-Rom roads into WorldGen
    void BuildLayout(WorldGen& world);
    void InitGpuResources();
    void Shutdown();

    // Returns newly discovered settlement name if player entered one, else empty string
    std::string UpdateDiscovery(Vector3 playerPos);
    void GatherNearbyColliders(Vector3 playerPos, float maxDist, std::vector<ColliderAABB>& outBoxes) const;
    void Render(RenderPass pass, ShaderPipeline& pipeline, Vector3 focusPos, float globalTime,
                const Texture2D* cottageTex = nullptr, const Texture2D* cobbleTex = nullptr) const;

    const std::vector<Settlement>& Settlements() const { return settlements_; }
    std::vector<Settlement>& SettlementsMutable()      { return settlements_; }
    int DiscoveredCount() const;
    Vector3 DragonRoostPos() const { return dragonRoostPos_; }

private:
    void PopulateHamlet(Settlement& s, const WorldGen& world, Rng& rng);
    void PopulateMarketVillage(Settlement& s, const WorldGen& world, Rng& rng);
    void PopulateWalledBastion(Settlement& s, const WorldGen& world, Rng& rng);
    void PopulateSkyCragSanctuary(Settlement& s, const WorldGen& world, Rng& rng);

    std::vector<Settlement> settlements_;
    Vector3 dragonRoostPos_{-720.0f, 28.0f, -680.0f};
    bool gpuReady_ = false;

    Mesh cottageMesh_{};
    Mesh longhouseMesh_{};
    Mesh forgeMesh_{};
    Mesh watchtowerMesh_{};
    Mesh stablesMesh_{};
    Mesh marketStallMesh_{};
    Mesh wellMesh_{};
    Mesh stoneWallMesh_{};
    Mesh gatehouseMesh_{};
    Mesh guildHallMesh_{};
    Mesh dragonRoostMesh_{};
    Mesh campfireMesh_{};
    Mesh fenceMesh_{};
    Mesh bannerMesh_{};
};

} // namespace ec
