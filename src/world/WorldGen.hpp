#pragma once

#include <cstdint>
#include <unordered_map>
#include <vector>
#include "raylib.h"
#include "core/Config.hpp"
#include "core/MathUtils.hpp"
#include "render/ShaderPipeline.hpp"

namespace ec {

enum class BiomeId : uint8_t {
    EmeraldValley = 0,
    RiverBasin,
    HighlandForest,
    VolcanicCrags
};

struct TerrainPlateau {
    Vector2 center{0.0f, 0.0f};
    float innerRadius = 18.0f;
    float outerRadius = 46.0f;
    float targetHeight = 2.0f;
};

struct RoadSpline {
    std::vector<Vector2> controlPoints;
    std::vector<Vector2> sampledPoints;
    float halfWidth = 4.6f;
    bool cobblestone = false;
};

struct BridgeSite {
    Vector3 pos{0.0f, 0.0f, 0.0f};
    float yaw = 0.0f;
    float length = 34.0f;
    float width = 9.0f;
};

struct TerrainChunk {
    int cx = 0;
    int cz = 0;
    Mesh mesh{};
    std::vector<Matrix> oakMatrices;
    std::vector<Matrix> pineMatrices;
    bool uploaded = false;
    uint64_t lastUsedFrame = 0;
};

// Pure-CPU deterministic 4 km x 4 km open world heightfield, biome & river/road system
// with LRU-streamed GPU terrain chunks and GPU-instanced stylized chibi trees.
class WorldGen {
public:
    void InitLayout(uint64_t seed = WORLD_SEED);
    void RegisterPlateau(Vector2 center, float innerRadius, float outerRadius, float targetHeight);
    void AddRoadSpline(const std::vector<Vector2>& controlPoints, float halfWidth = 4.6f, bool cobblestone = false);
    void FinalizeLayout(); // Detects river/road bridge crossings

    // Deterministic height, slope, biome & spline queries (headless-safe for CTest)
    float SampleBaseHeight(float x, float z) const;
    float SampleHeight(float x, float z) const;
    Vector3 SampleNormal(float x, float z) const;
    float SampleRiverDistance(float x, float z) const;
    float SampleRoadWeight(float x, float z, bool* outCobble = nullptr) const;
    BiomeId SampleBiome(float x, float z) const;
    Color SampleBiomeColor(float x, float z, float height, float normalY) const;

    const std::vector<Vector2>& RiverSamples() const { return riverSamples_; }
    const std::vector<RoadSpline>& Roads() const     { return roads_; }
    const std::vector<BridgeSite>& Bridges() const   { return bridges_; }
    const std::vector<TerrainPlateau>& Plateaus() const { return plateaus_; }

    // Pure-CPU procedural world map image (no OpenGL context needed)
    Image GenerateWorldMapImage(int size = 256) const;

    // GPU resource lifecycle & chunk streaming
    void InitGpuResources();
    void Shutdown();
    void UpdateStreaming(Vector3 focusPos, int chunkRadius, int maxTreesPerChunk);
    void Render(RenderPass pass, ShaderPipeline& pipeline, Vector3 focusPos, float globalTime,
                const Texture2D* grassTex = nullptr, const Texture2D* cobbleTex = nullptr) const;

    size_t ResidentChunkCount() const { return chunks_.size(); }
    int ActiveTreeInstanceCount() const { return lastTreeCount_; }
    uint64_t Seed() const { return seed_; }

    static int64_t ChunkKey(int cx, int cz) {
        return (static_cast<int64_t>(cx) << 32) ^ static_cast<uint32_t>(cz);
    }

private:
    TerrainChunk BuildChunkCpu(int cx, int cz, int maxTreesPerChunk) const;
    void BuildRiverWaterMesh();
    void BuildSharedFoliageMeshes();
    void BuildBridgeMesh();
    static float MinDistToPolyline(Vector2 p, const std::vector<Vector2>& poly, Vector2* outNearest = nullptr, Vector2* outDir = nullptr);

    uint64_t seed_ = WORLD_SEED;
    uint32_t noiseSeed_ = 0x51A74D9Fu;
    uint64_t frameCounter_ = 0;
    int lastTreeCount_ = 0;

    std::vector<Vector2> riverControl_;
    std::vector<Vector2> riverSamples_;
    std::vector<TerrainPlateau> plateaus_;
    std::vector<RoadSpline> roads_;
    std::vector<BridgeSite> bridges_;

    std::unordered_map<int64_t, TerrainChunk> chunks_;
    bool gpuReady_ = false;
    Mesh oakTreeMesh_{};
    Mesh pineTreeMesh_{};
    Mesh bridgeMesh_{};
    Mesh waterMesh_{};
};

} // namespace ec
