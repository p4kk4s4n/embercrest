#include "world/WorldGen.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include "render/ProceduralMesh.hpp"

namespace ec {

namespace {

std::vector<Vector2> SampleCatmullRomPolyline(const std::vector<Vector2>& ctrl, int stepsPerSeg) {
    std::vector<Vector2> out;
    if (ctrl.size() < 2) return out;
    const size_t n = ctrl.size();
    for (size_t i = 0; i + 1 < n; ++i) {
        const Vector2 p0 = (i > 0) ? ctrl[i - 1] : ctrl[i];
        const Vector2 p1 = ctrl[i];
        const Vector2 p2 = ctrl[i + 1];
        const Vector2 p3 = (i + 2 < n) ? ctrl[i + 2] : ctrl[i + 1];
        for (int s = 0; s < stepsPerSeg; ++s) {
            const float t = static_cast<float>(s) / static_cast<float>(stepsPerSeg);
            out.push_back(EvalCatmullRom(p0, p1, p2, p3, t));
        }
    }
    out.push_back(ctrl.back());
    return out;
}

float RidgedFbm2D(float x, float z, uint32_t seed, int octaves) {
    float sum = 0.0f;
    float amp = 0.5f;
    float freq = 1.0f;
    float norm = 0.0f;
    for (int i = 0; i < octaves; ++i) {
        const float n = ValueNoise2D(x * freq, z * freq, seed + static_cast<uint32_t>(i * 131));
        const float ridge = 1.0f - std::fabs(n * 2.0f - 1.0f);
        sum += ridge * ridge * amp;
        norm += amp;
        amp *= 0.5f;
        freq *= 2.05f;
    }
    return (norm > 0.0f) ? (sum / norm) : 0.0f;
}

MeshData BuildChibiOakMesh() {
    MeshData m;
    const Color bark{114, 78, 52, 255};
    const Color leafDark{52, 128, 62, 255};
    const Color leafMid{74, 158, 72, 255};
    const Color leafTop{108, 186, 86, 255};

    MeshData trunk = ProceduralMesh::BuildTaperedCapsule(0.62f, 0.36f, 4.2f, 10, 4, bark, ProceduralMesh::kMatWood);
    m.Append(trunk, MatrixTranslate(0.0f, 0.0f, 0.0f), "OakTrunk");

    auto addCanopy = [&](Vector3 offset, float r, Color c) {
        MeshData blob = ProceduralMesh::BuildLoopIcosphere(r, 2, c, ProceduralMesh::kMatFoliage);
        m.Append(blob, MatrixTranslate(offset.x, offset.y, offset.z), "OakCanopy");
    };
    addCanopy({0.0f, 5.2f, 0.0f}, 2.45f, leafMid);
    addCanopy({1.35f, 4.6f, 0.7f}, 1.65f, leafDark);
    addCanopy({-1.25f, 4.7f, -0.6f}, 1.75f, leafDark);
    addCanopy({0.25f, 6.45f, -0.25f}, 1.50f, leafTop);
    addCanopy({-0.6f, 4.45f, 1.25f}, 1.45f, leafMid);
    return m;
}

MeshData BuildChibiPineMesh() {
    MeshData m;
    const Color bark{96, 66, 48, 255};
    const Color p1{34, 92, 62, 255};
    const Color p2{44, 114, 74, 255};
    const Color p3{62, 136, 88, 255};

    MeshData trunk = ProceduralMesh::BuildTaperedCapsule(0.45f, 0.25f, 5.6f, 8, 3, bark, ProceduralMesh::kMatWood);
    m.Append(trunk, MatrixIdentity(), "PineTrunk");

    std::vector<Vector2> tier1 = {{0.05f, 2.15f}, {2.45f, 0.0f}, {0.20f, 0.0f}};
    std::vector<Vector2> tier2 = {{0.05f, 2.25f}, {1.95f, 0.0f}, {0.16f, 0.0f}};
    std::vector<Vector2> tier3 = {{0.04f, 2.15f}, {1.35f, 0.0f}, {0.12f, 0.0f}};

    m.Append(ProceduralMesh::BuildLatheCatmullRom(tier1, 14, 2, p1, ProceduralMesh::kMatFoliage),
             MatrixTranslate(0.0f, 2.0f, 0.0f), "PineT1");
    m.Append(ProceduralMesh::BuildLatheCatmullRom(tier2, 14, 2, p2, ProceduralMesh::kMatFoliage),
             MatrixTranslate(0.0f, 3.6f, 0.0f), "PineT2");
    m.Append(ProceduralMesh::BuildLatheCatmullRom(tier3, 14, 2, p3, ProceduralMesh::kMatFoliage),
             MatrixTranslate(0.0f, 5.1f, 0.0f), "PineT3");
    return m;
}

MeshData BuildStoneBridgeMesh() {
    MeshData m;
    const Color stone{146, 142, 136, 255};
    const Color trim{112, 108, 106, 255};
    // Arch deck spanning local Z in [-17, +17], width X in [-4.5, +4.5]
    MeshData deck = ProceduralMesh::BuildBeveledBox(8.6f, 1.3f, 34.0f, 0.2f, stone, ProceduralMesh::kMatStone);
    m.Append(deck, MatrixTranslate(0.0f, 1.9f, 0.0f), "BridgeDeck");

    // Side parapets & posts
    MeshData rail = ProceduralMesh::BuildBeveledBox(0.7f, 1.15f, 34.0f, 0.12f, trim, ProceduralMesh::kMatStone);
    m.Append(rail, MatrixTranslate(-3.95f, 3.05f, 0.0f), "BridgeRailL");
    m.Append(rail, MatrixTranslate( 3.95f, 3.05f, 0.0f), "BridgeRailR");

    // Arched piers dipping below river bed
    MeshData pier = ProceduralMesh::BuildBeveledBox(9.2f, 8.0f, 4.4f, 0.3f, trim, ProceduralMesh::kMatStone);
    m.Append(pier, MatrixTranslate(0.0f, -2.1f, -11.5f), "Pier1");
    m.Append(pier, MatrixTranslate(0.0f, -2.1f,  11.5f), "Pier2");

    // Low decorative bollards
    MeshData post = ProceduralMesh::BuildTaperedCapsule(0.45f, 0.36f, 1.6f, 10, 2, stone, ProceduralMesh::kMatStone);
    for (float z : {-16.0f, -8.0f, 0.0f, 8.0f, 16.0f}) {
        m.Append(post, MatrixTranslate(-3.95f, 2.8f, z), "PostL");
        m.Append(post, MatrixTranslate( 3.95f, 2.8f, z), "PostR");
    }
    return m;
}

} // namespace

void WorldGen::InitLayout(uint64_t seed) {
    seed_ = seed;
    noiseSeed_ = static_cast<uint32_t>(seed ^ (seed >> 32)) ^ 0x51A74D9Fu;
    plateaus_.clear();
    roads_.clear();
    bridges_.clear();

    // Winding central river running NW -> SE across the 4 km valley
    riverControl_ = {
        {-1850.0f, -1100.0f},
        {-1150.0f,  -620.0f},
        { -520.0f,  -160.0f},
        {  -60.0f,   210.0f},
        {  380.0f,   620.0f},
        {  960.0f,  1120.0f},
        { 1750.0f,  1780.0f}
    };
    riverSamples_ = SampleCatmullRomPolyline(riverControl_, 16);

    // Core starter plateau: Oakhaven Ruins (SW emerald valley)
    RegisterPlateau({OAKHAVEN_WORLD_X, OAKHAVEN_WORLD_Z}, 28.0f, 70.0f, 2.4f);

    // Multi-tiered Ashfang Stronghold crag plateau (NE volcanic crags)
    RegisterPlateau({STRONGHOLD_WORLD_X, STRONGHOLD_WORLD_Z}, 125.0f, 240.0f, 18.0f);
    // Slight raised outer approach terrace SW of Stronghold
    RegisterPlateau({STRONGHOLD_WORLD_X - 115.0f, STRONGHOLD_WORLD_Z + 115.0f}, 36.0f, 82.0f, 14.0f);
}

void WorldGen::RegisterPlateau(Vector2 center, float innerRadius, float outerRadius, float targetHeight) {
    plateaus_.push_back({center, innerRadius, outerRadius, targetHeight});
}

void WorldGen::AddRoadSpline(const std::vector<Vector2>& controlPoints, float halfWidth, bool cobblestone) {
    if (controlPoints.size() < 2) return;
    RoadSpline r;
    r.controlPoints = controlPoints;
    r.sampledPoints = SampleCatmullRomPolyline(controlPoints, 12);
    r.halfWidth = halfWidth;
    r.cobblestone = cobblestone;
    roads_.push_back(std::move(r));
}

void WorldGen::FinalizeLayout() {
    bridges_.clear();
    // Auto-place stone bridges wherever a road spline crosses near the river centerline
    for (const auto& road : roads_) {
        for (size_t i = 0; i + 1 < road.sampledPoints.size(); ++i) {
            const Vector2 a = road.sampledPoints[i];
            const Vector2 b = road.sampledPoints[i + 1];
            const Vector2 mid{(a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f};
            const float d = SampleRiverDistance(mid.x, mid.y);
            if (d < 9.0f) {
                bool dup = false;
                for (const auto& ex : bridges_) {
                    if (Dist2D(ex.pos.x, ex.pos.z, mid.x, mid.y) < 75.0f) {
                        dup = true;
                        break;
                    }
                }
                if (!dup) {
                    const float yaw = std::atan2(b.x - a.x, b.y - a.y);
                    bridges_.push_back({{mid.x, WATER_LEVEL + 0.1f, mid.y}, yaw, 34.0f, 9.0f});
                    // Flatten gentle bridge ramps on both banks
                    RegisterPlateau(mid, 14.0f, 32.0f, WATER_LEVEL + 2.0f);
                }
            }
        }
    }
}

float WorldGen::MinDistToPolyline(Vector2 p, const std::vector<Vector2>& poly, Vector2* outNearest, Vector2* outDir) {
    if (poly.empty()) return 99999.0f;
    if (poly.size() == 1) {
        if (outNearest) *outNearest = poly[0];
        return Dist2D(p.x, p.y, poly[0].x, poly[0].y);
    }
    float bestSq = std::numeric_limits<float>::max();
    Vector2 bestPt = poly[0];
    Vector2 bestDir{1.0f, 0.0f};
    for (size_t i = 0; i + 1 < poly.size(); ++i) {
        const Vector2 a = poly[i];
        const Vector2 b = poly[i + 1];
        const float abx = b.x - a.x;
        const float aby = b.y - a.y;
        const float lenSq = abx * abx + aby * aby;
        float t = 0.0f;
        if (lenSq > 1e-6f) {
            t = ClampF(((p.x - a.x) * abx + (p.y - a.y) * aby) / lenSq, 0.0f, 1.0f);
        }
        const Vector2 q{a.x + abx * t, a.y + aby * t};
        const float dx = p.x - q.x;
        const float dy = p.y - q.y;
        const float dSq = dx * dx + dy * dy;
        if (dSq < bestSq) {
            bestSq = dSq;
            bestPt = q;
            bestDir = {abx, aby};
        }
    }
    if (outNearest) *outNearest = bestPt;
    if (outDir) *outDir = bestDir;
    return std::sqrt(bestSq);
}

float WorldGen::SampleRiverDistance(float x, float z) const {
    return MinDistToPolyline({x, z}, riverSamples_);
}

float WorldGen::SampleRoadWeight(float x, float z, bool* outCobble) const {
    float best = 0.0f;
    bool cobble = false;
    const Vector2 p{x, z};
    for (const auto& road : roads_) {
        const float d = MinDistToPolyline(p, road.sampledPoints);
        if (d < road.halfWidth + 3.0f) {
            const float w = 1.0f - SmoothStep(road.halfWidth * 0.55f, road.halfWidth + 3.0f, d);
            if (w > best) {
                best = w;
                cobble = road.cobblestone;
            }
        }
    }
    if (outCobble) *outCobble = cobble;
    return best;
}

float WorldGen::SampleBaseHeight(float x, float z) const {
    const float distStronghold = Dist2D(x, z, STRONGHOLD_WORLD_X, STRONGHOLD_WORLD_Z);
    const float distOakhaven   = Dist2D(x, z, OAKHAVEN_WORLD_X, OAKHAVEN_WORLD_Z);

    // Broad rolling meadow hills
    const float hills = (Fbm2D(x * 0.0014f, z * 0.0014f, noiseSeed_, 5) - 0.35f) * 28.0f;
    const float detail = (Fbm2D(x * 0.0072f, z * 0.0072f, noiseSeed_ + 77u, 3) - 0.5f) * 4.2f;

    // Highland ridges in NW & north
    const float nwMask = SmoothStep(-400.0f, 950.0f, -z * 0.7f - x * 0.45f);
    const float ridges = RidgedFbm2D(x * 0.0019f, z * 0.0019f, noiseSeed_ + 303u, 4);
    const float highlandLift = nwMask * ridges * 38.0f;

    // Volcanic crag uplift framing the NE Ashfang Stronghold
    const float ashMask = 1.0f - SmoothStep(240.0f, 880.0f, distStronghold);
    const float ashPeaks = ashMask * (12.0f + ridges * 46.0f);

    // Gentle SW emerald valley basin around Oakhaven Ruins
    const float oakMask = 1.0f - SmoothStep(120.0f, 520.0f, distOakhaven);
    float h = hills + detail + highlandLift + ashPeaks;
    h = LerpF(h, 2.2f + detail * 0.35f, oakMask * 0.85f);

    // Outer world border rim mountains so player stays visually enclosed in the 4 km valley
    const float edgeDist = std::max(std::fabs(x), std::fabs(z));
    if (edgeDist > 1680.0f) {
        const float rimT = SmoothStep(1680.0f, WORLD_HALF_EXTENT, edgeDist);
        h += rimT * (48.0f + ridges * 52.0f);
    }

    // Carve winding central river channel
    const float rDist = SampleRiverDistance(x, z);
    if (rDist < 48.0f) {
        const float carve = 1.0f - SmoothStep(10.0f, 48.0f, rDist);
        h = LerpF(h, WATER_LEVEL - 4.2f, carve * 0.94f);
    }
    return h;
}

float WorldGen::SampleHeight(float x, float z) const {
    float h = SampleBaseHeight(x, z);

    // Smooth plateau flattening for Oakhaven, all 9 villages, camps & Stronghold
    for (const auto& p : plateaus_) {
        const float d = Dist2D(x, z, p.center.x, p.center.y);
        if (d < p.outerRadius) {
            const float w = 1.0f - SmootherStep(p.innerRadius, p.outerRadius, d);
            h = LerpF(h, p.targetHeight, w);
        }
    }

    // Ensure bridge crossings remain dry at deck height
    for (const auto& b : bridges_) {
        const float d = Dist2D(x, z, b.pos.x, b.pos.z);
        if (d < 19.0f) {
            const float w = 1.0f - SmoothStep(9.0f, 19.0f, d);
            h = std::max(h, LerpF(h, WATER_LEVEL + 1.9f, w));
        }
    }
    return h;
}

Vector3 WorldGen::SampleNormal(float x, float z) const {
    constexpr float e = 2.0f;
    const float hL = SampleHeight(x - e, z);
    const float hR = SampleHeight(x + e, z);
    const float hD = SampleHeight(x, z - e);
    const float hU = SampleHeight(x, z + e);
    return SafeNormalize({hL - hR, 2.0f * e, hD - hU}, {0.0f, 1.0f, 0.0f});
}

BiomeId WorldGen::SampleBiome(float x, float z) const {
    const float distStronghold = Dist2D(x, z, STRONGHOLD_WORLD_X, STRONGHOLD_WORLD_Z);
    if (distStronghold < 720.0f) return BiomeId::VolcanicCrags;
    if (SampleRiverDistance(x, z) < 42.0f) return BiomeId::RiverBasin;
    const float h = SampleHeight(x, z);
    if (h > 19.0f || (-z > 250.0f && x < 550.0f)) return BiomeId::HighlandForest;
    return BiomeId::EmeraldValley;
}

Color WorldGen::SampleBiomeColor(float x, float z, float height, float normalY) const {
    const float distStronghold = Dist2D(x, z, STRONGHOLD_WORLD_X, STRONGHOLD_WORLD_Z);
    const float ashT = 1.0f - SmoothStep(340.0f, 820.0f, distStronghold);
    const float rDist = SampleRiverDistance(x, z);
    const float sandT = 1.0f - SmoothStep(14.0f, 34.0f, rDist);

    const Color meadowA{96, 166, 78, 255};
    const Color meadowB{128, 184, 92, 255};
    const Color pineGrass{64, 126, 68, 255};
    const Color highlandStone{126, 130, 128, 255};
    const Color riverSand{188, 174, 134, 255};
    const Color ashDirt{76, 60, 56, 255};
    const Color basalt{46, 38, 44, 255};
    const Color dirtRoad{166, 134, 94, 255};
    const Color cobbleRoad{148, 142, 134, 255};

    const float patch = Fbm2D(x * 0.012f, z * 0.012f, noiseSeed_ + 19u, 3);
    Color c = LerpColor(meadowA, meadowB, patch);

    // Highland pine turf & mountain rock
    const float highT = SmoothStep(14.0f, 34.0f, height);
    c = LerpColor(c, pineGrass, highT * 0.72f);
    const float peakT = SmoothStep(38.0f, 62.0f, height);
    c = LerpColor(c, highlandStone, peakT * 0.85f);

    // River banks
    c = LerpColor(c, riverSand, sandT * 0.85f);

    // Volcanic NE ashlands
    c = LerpColor(c, LerpColor(ashDirt, basalt, patch), ashT);

    // Steep cliff darkening
    const float slopeT = SmoothStep(0.18f, 0.42f, 1.0f - ClampF(normalY, 0.0f, 1.0f));
    c = LerpColor(c, LerpColor(highlandStone, basalt, ashT), slopeT * 0.75f);

    // Road spline stamping
    bool cobble = false;
    const float roadW = SampleRoadWeight(x, z, &cobble);
    if (roadW > 0.01f) {
        c = LerpColor(c, cobble ? cobbleRoad : dirtRoad, roadW * 0.92f);
    }
    return c;
}

Image WorldGen::GenerateWorldMapImage(int size) const {
    const int s = std::clamp(size, 64, 512);
    Image img = GenImageColor(s, s, BLACK);
    Color* pixels = static_cast<Color*>(img.data);
    const Color waterCol{52, 128, 188, 255};

    for (int py = 0; py < s; ++py) {
        const float z = -WORLD_HALF_EXTENT + (static_cast<float>(py) / static_cast<float>(s - 1)) * WORLD_SIZE_METERS;
        for (int px = 0; px < s; ++px) {
            const float x = -WORLD_HALF_EXTENT + (static_cast<float>(px) / static_cast<float>(s - 1)) * WORLD_SIZE_METERS;
            const float h = SampleHeight(x, z);
            if (h <= WATER_LEVEL + 0.15f) {
                pixels[py * s + px] = waterCol;
                continue;
            }
            const Vector3 n = SampleNormal(x, z);
            Color c = SampleBiomeColor(x, z, h, n.y);
            // Subtle topographic hillshade from NW sunlight
            const float shade = ClampF(0.75f + Vector3DotProduct(n, {-0.45f, 0.78f, -0.40f}) * 0.42f, 0.55f, 1.18f);
            pixels[py * s + px] = ScaleColor(c, shade);
        }
    }
    return img;
}

void WorldGen::InitGpuResources() {
    if (gpuReady_) return;
    BuildSharedFoliageMeshes();
    BuildBridgeMesh();
    BuildRiverWaterMesh();
    gpuReady_ = true;
}

void WorldGen::BuildSharedFoliageMeshes() {
    oakTreeMesh_  = BuildChibiOakMesh().UploadToRaylibMesh();
    pineTreeMesh_ = BuildChibiPineMesh().UploadToRaylibMesh();
}

void WorldGen::BuildBridgeMesh() {
    bridgeMesh_ = BuildStoneBridgeMesh().UploadToRaylibMesh();
}

void WorldGen::BuildRiverWaterMesh() {
    if (riverSamples_.size() < 2) return;
    MeshData m;
    const Color water{62, 152, 206, 215};
    constexpr float halfW = 19.0f;
    for (size_t i = 0; i < riverSamples_.size(); ++i) {
        const Vector2 cur = riverSamples_[i];
        const Vector2 prev = (i > 0) ? riverSamples_[i - 1] : cur;
        const Vector2 next = (i + 1 < riverSamples_.size()) ? riverSamples_[i + 1] : cur;
        const Vector2 tan{next.x - prev.x, next.y - prev.y};
        const float len = std::max(std::sqrt(tan.x * tan.x + tan.y * tan.y), 1e-4f);
        const Vector2 perp{-tan.y / len, tan.x / len};

        m.positions.push_back({cur.x - perp.x * halfW, WATER_LEVEL, cur.y - perp.y * halfW});
        m.positions.push_back({cur.x + perp.x * halfW, WATER_LEVEL, cur.y + perp.y * halfW});
        m.normals.push_back({0.0f, 1.0f, 0.0f});
        m.normals.push_back({0.0f, 1.0f, 0.0f});
        m.uvs.push_back({0.0f, static_cast<float>(i) * 0.25f});
        m.uvs.push_back({1.0f, static_cast<float>(i) * 0.25f});
        m.matParams.push_back({0.25f, 0.14f});
        m.matParams.push_back({0.25f, 0.14f});
        m.colors.push_back(water);
        m.colors.push_back(water);

        if (i + 1 < riverSamples_.size()) {
            const uint16_t b = static_cast<uint16_t>(i * 2);
            m.indices.push_back(b);
            m.indices.push_back(static_cast<uint16_t>(b + 2));
            m.indices.push_back(static_cast<uint16_t>(b + 1));
            m.indices.push_back(static_cast<uint16_t>(b + 1));
            m.indices.push_back(static_cast<uint16_t>(b + 2));
            m.indices.push_back(static_cast<uint16_t>(b + 3));
        }
    }
    waterMesh_ = m.UploadToRaylibMesh();
}

TerrainChunk WorldGen::BuildChunkCpu(int cx, int cz, int maxTreesPerChunk) const {
    TerrainChunk chunk;
    chunk.cx = cx;
    chunk.cz = cz;
    chunk.lastUsedFrame = frameCounter_;

    const float startX = static_cast<float>(cx) * TERRAIN_CHUNK_SIZE;
    const float startZ = static_cast<float>(cz) * TERRAIN_CHUNK_SIZE;
    const int N = TERRAIN_CHUNK_QUADS;
    const float step = TERRAIN_CHUNK_SIZE / static_cast<float>(N);

    MeshData m;
    const size_t vCount = static_cast<size_t>((N + 1) * (N + 1));
    m.positions.reserve(vCount);
    m.normals.reserve(vCount);
    m.uvs.reserve(vCount);
    m.matParams.reserve(vCount);
    m.colors.reserve(vCount);
    m.indices.reserve(static_cast<size_t>(N * N * 6));

    for (int gz = 0; gz <= N; ++gz) {
        const float wz = startZ + static_cast<float>(gz) * step;
        for (int gx = 0; gx <= N; ++gx) {
            const float wx = startX + static_cast<float>(gx) * step;
            const float wy = SampleHeight(wx, wz);
            const Vector3 n = SampleNormal(wx, wz);
            const Color col = SampleBiomeColor(wx, wz, wy, n.y);

            m.positions.push_back({wx, wy, wz});
            m.normals.push_back(n);
            m.uvs.push_back({wx * 0.05f, wz * 0.05f});
            m.matParams.push_back({0.0f, 0.88f});
            m.colors.push_back(col);
        }
    }

    for (int gz = 0; gz < N; ++gz) {
        for (int gx = 0; gx < N; ++gx) {
            const uint16_t i0 = static_cast<uint16_t>(gz * (N + 1) + gx);
            const uint16_t i1 = static_cast<uint16_t>(i0 + 1);
            const uint16_t i2 = static_cast<uint16_t>(i0 + (N + 1));
            const uint16_t i3 = static_cast<uint16_t>(i2 + 1);
            m.indices.push_back(i0);
            m.indices.push_back(i2);
            m.indices.push_back(i1);
            m.indices.push_back(i1);
            m.indices.push_back(i2);
            m.indices.push_back(i3);
        }
    }

    chunk.mesh = m.UploadToRaylibMesh();
    chunk.uploaded = true;

    // Deterministic GPU-instanced stylized oak & pine trees
    const uint64_t cSeed = seed_ ^ (static_cast<uint64_t>(Hash2D(cx, cz, noiseSeed_)) << 17);
    Rng rng(cSeed);
    for (int i = 0; i < maxTreesPerChunk; ++i) {
        const float tx = startX + rng.Range(5.0f, TERRAIN_CHUNK_SIZE - 5.0f);
        const float tz = startZ + rng.Range(5.0f, TERRAIN_CHUNK_SIZE - 5.0f);
        if (std::fabs(tx) > WORLD_HALF_EXTENT - 40.0f || std::fabs(tz) > WORLD_HALF_EXTENT - 40.0f) continue;

        const BiomeId biome = SampleBiome(tx, tz);
        if (biome == BiomeId::VolcanicCrags) continue; // Keep volcanic crags barren & dramatic
        if (SampleRiverDistance(tx, tz) < 26.0f) continue;
        if (SampleRoadWeight(tx, tz) > 0.08f) continue;

        // Avoid placing trees inside flattened settlement/camp plateaus
        bool onPlateau = false;
        for (const auto& p : plateaus_) {
            if (Dist2D(tx, tz, p.center.x, p.center.y) < p.innerRadius + 8.0f) {
                onPlateau = true;
                break;
            }
        }
        if (onPlateau) continue;

        const float ty = SampleHeight(tx, tz);
        if (ty < WATER_LEVEL + 0.8f) continue;
        const Vector3 tn = SampleNormal(tx, tz);
        if (tn.y < 0.82f) continue;

        const float sc = rng.Range(0.95f, 1.85f);
        const float yaw = rng.Range(0.0f, kTwoPi);
        const Matrix xform = MatrixFromPosYawScale({tx, ty - 0.15f, tz}, yaw, {sc, sc, sc});
        if (biome == BiomeId::HighlandForest || rng.Chance(0.45f)) {
            chunk.pineMatrices.push_back(xform);
        } else {
            chunk.oakMatrices.push_back(xform);
        }
    }

    return chunk;
}

void WorldGen::UpdateStreaming(Vector3 focusPos, int chunkRadius, int maxTreesPerChunk) {
    if (!gpuReady_) return;
    ++frameCounter_;

    const int fcx = static_cast<int>(std::floor(focusPos.x / TERRAIN_CHUNK_SIZE));
    const int fcz = static_cast<int>(std::floor(focusPos.z / TERRAIN_CHUNK_SIZE));

    int trees = 0;
    for (int dz = -chunkRadius; dz <= chunkRadius; ++dz) {
        for (int dx = -chunkRadius; dx <= chunkRadius; ++dx) {
            const int cx = fcx + dx;
            const int cz = fcz + dz;
            const int64_t key = ChunkKey(cx, cz);
            auto it = chunks_.find(key);
            if (it == chunks_.end()) {
                TerrainChunk ch = BuildChunkCpu(cx, cz, maxTreesPerChunk);
                trees += static_cast<int>(ch.oakMatrices.size() + ch.pineMatrices.size());
                chunks_.emplace(key, std::move(ch));
            } else {
                it->second.lastUsedFrame = frameCounter_;
                trees += static_cast<int>(it->second.oakMatrices.size() + it->second.pineMatrices.size());
            }
        }
    }
    lastTreeCount_ = trees;

    // Evict stale chunks beyond cache capacity (LRU)
    const size_t maxKeep = static_cast<size_t>((chunkRadius * 2 + 3) * (chunkRadius * 2 + 3));
    if (chunks_.size() > maxKeep) {
        for (auto it = chunks_.begin(); it != chunks_.end();) {
            if (frameCounter_ - it->second.lastUsedFrame > 120) {
                if (it->second.uploaded) UnloadMesh(it->second.mesh);
                it = chunks_.erase(it);
            } else {
                ++it;
            }
        }
    }
}

void WorldGen::Render(RenderPass pass, ShaderPipeline& pipeline, Vector3 focusPos, float globalTime,
                    const Texture2D* grassTex, const Texture2D* cobbleTex) const {
    if (!gpuReady_) return;
    (void)globalTime;

    const float cullDist = TERRAIN_CHUNK_SIZE * 3.6f;
    for (const auto& kv : chunks_) {
        const TerrainChunk& ch = kv.second;
        const float midX = (static_cast<float>(ch.cx) + 0.5f) * TERRAIN_CHUNK_SIZE;
        const float midZ = (static_cast<float>(ch.cz) + 0.5f) * TERRAIN_CHUNK_SIZE;
        if (Dist2D(focusPos.x, focusPos.z, midX, midZ) > cullDist) continue;

        if (pass != RenderPass::Outline) {
            pipeline.DrawMeshPart(pass, ch.mesh, MatrixIdentity(), WHITE, nullptr, grassTex, true);
        }
        if (!ch.oakMatrices.empty()) {
            pipeline.DrawMeshInstancedPart(pass, oakTreeMesh_, ch.oakMatrices.data(),
                                           static_cast<int>(ch.oakMatrices.size()), WHITE,
                                           &ProceduralMesh::kMatFoliage);
        }
        if (!ch.pineMatrices.empty()) {
            pipeline.DrawMeshInstancedPart(pass, pineTreeMesh_, ch.pineMatrices.data(),
                                           static_cast<int>(ch.pineMatrices.size()), WHITE,
                                           &ProceduralMesh::kMatFoliage);
        }
    }

    // Arched stone bridges across the central river
    for (const auto& b : bridges_) {
        if (Dist2D(focusPos.x, focusPos.z, b.pos.x, b.pos.z) < BUILDING_DRAW_DIST) {
            pipeline.DrawMeshPart(pass, bridgeMesh_,
                                  MatrixFromPosYawScale(b.pos, b.yaw, {1.0f, 1.0f, 1.0f}),
                                  WHITE, &ProceduralMesh::kMatStone, cobbleTex);
        }
    }

    // Translucent river water surface (Cel pass only)
    if (pass == RenderPass::Cel && waterMesh_.vertexCount > 0) {
        const MaterialSpec waterMat{0.20f, 0.14f, 0.08f};
        pipeline.DrawMeshPart(RenderPass::Cel, waterMesh_, MatrixIdentity(),
                              {195, 232, 255, 225}, &waterMat);
    }
}

void WorldGen::Shutdown() {
    if (!gpuReady_) return;
    for (auto& kv : chunks_) {
        if (kv.second.uploaded) UnloadMesh(kv.second.mesh);
    }
    chunks_.clear();
    if (oakTreeMesh_.vertexCount > 0)  UnloadMesh(oakTreeMesh_);
    if (pineTreeMesh_.vertexCount > 0) UnloadMesh(pineTreeMesh_);
    if (bridgeMesh_.vertexCount > 0)   UnloadMesh(bridgeMesh_);
    if (waterMesh_.vertexCount > 0)    UnloadMesh(waterMesh_);
    oakTreeMesh_ = {};
    pineTreeMesh_ = {};
    bridgeMesh_ = {};
    waterMesh_ = {};
    gpuReady_ = false;
}

} // namespace ec
