#pragma once

#include <cstdint>
#include <string>
#include <vector>
#include "raylib.h"
#include "core/MathUtils.hpp"
#include "render/CameraRig.hpp"
#include "render/ShaderPipeline.hpp"
#include "world/SettlementBuilder.hpp"
#include "world/WorldGen.hpp"

namespace ec {

enum class CampZone : uint8_t {
    OuterScout = 0,       // 1-tent scout campfire (2-3 Tier 0-1)
    MidPalisade,          // Palisade outpost + watchtowers + chest (5-7 Tier 1-2)
    PerimeterWarCamp,     // Fortified war-camp + barricades + Outriders (9-12 Tier 2-4)
    AshfangStronghold     // Multi-courtyard Stronghold + Warlord Malakor (Tier 5)
};

struct EnemySpawnDef {
    int tier = 0; // 0..5 matching AshfangTier
    Vector3 pos{0.0f, 0.0f, 0.0f};
    float yaw = 0.0f;
    int campId = -1;
};

struct EnemyCamp {
    int id = 0;
    std::string name;
    CampZone zone = CampZone::OuterScout;
    Vector3 center{0.0f, 0.0f, 0.0f};
    float radius = 20.0f;
    float distToStronghold = 0.0f;
    bool cleared = false;
    bool lootClaimed = false;
    Vector3 chestPos{0.0f, 0.0f, 0.0f};
    std::vector<BuildingInstance> props;
    std::vector<ColliderAABB> colliders;
    std::vector<EnemySpawnDef> spawns;
};

class CampBuilder {
public:
    void BuildLayout(WorldGen& world, const SettlementBuilder& settlements);
    void InitGpuResources();
    void Shutdown();

    void GatherNearbyColliders(Vector3 playerPos, float maxDist, std::vector<ColliderAABB>& outBoxes) const;
    void Render(RenderPass pass, ShaderPipeline& pipeline, Vector3 focusPos, float globalTime,
                const Texture2D* strongholdTex = nullptr) const;

    const std::vector<EnemyCamp>& Camps() const { return camps_; }
    std::vector<EnemyCamp>& CampsMutable()      { return camps_; }
    int ClearedCount() const;
    int StrongholdCampId() const { return strongholdCampId_; }
    bool IsStrongholdGateOpen() const { return strongholdGateOpen_; }
    void SetStrongholdGateOpen(bool open) { strongholdGateOpen_ = open; }

    Vector3 StrongholdGatePos() const { return strongholdGatePos_; }
    Vector3 StrongholdArenaPos() const { return strongholdArenaPos_; }
    Vector3 StrongholdForgePos() const { return strongholdForgePos_; }
    Vector3 StrongholdRitualPos() const { return strongholdRitualPos_; }

private:
    void PopulateOuterCamp(EnemyCamp& c, const WorldGen& world, Rng& rng);
    void PopulateMidCamp(EnemyCamp& c, const WorldGen& world, Rng& rng);
    void PopulatePerimeterCamp(EnemyCamp& c, const WorldGen& world, Rng& rng);
    void BuildFullAshfangStronghold(EnemyCamp& c, const WorldGen& world);

    std::vector<EnemyCamp> camps_;
    int strongholdCampId_ = -1;
    bool strongholdGateOpen_ = false;
    Vector3 strongholdGatePos_{};
    Vector3 strongholdArenaPos_{};
    Vector3 strongholdForgePos_{};
    Vector3 strongholdRitualPos_{};
    bool gpuReady_ = false;

    Mesh warTentMesh_{};
    Mesh palisadeMesh_{};
    Mesh barricadeMesh_{};
    Mesh trainingDummyMesh_{};
    Mesh brazierMesh_{};
    Mesh lootChestMesh_{};
    Mesh watchtowerMesh_{};
    Mesh campfireMesh_{};

    // Full Ashfang Stronghold obsidian & lava-veined architectural modules
    Mesh obsidianWallMesh_{};
    Mesh obsidianTowerMesh_{};
    Mesh sealedRuneGateMesh_{};
    Mesh lavaBridgeMesh_{};
    Mesh warForgeMesh_{};
    Mesh ritualMonolithMesh_{};
    Mesh ritualLavaPitMesh_{};
    Mesh keepGatehouseMesh_{};
    Mesh keepSpireMesh_{};
    Mesh throneChairMesh_{};
    Mesh cragPeakMesh_{};
    Mesh lavaWaterfallMesh_{};
    Mesh stoneStairsMesh_{};
    Mesh wolfBannerMesh_{};
};

} // namespace ec
