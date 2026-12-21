#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <vector>
#include "raylib.h"

namespace ec {

// PBR-style material parameters encoded per-vertex via texcoords2 AND per sub-mesh tag
struct MaterialSpec {
    float metallic  = 0.08f; // 0 = dielectric cloth/skin/grass, 1 = polished steel/gold
    float roughness = 0.56f; // 0 = mirror-glossy, 1 = velvety matte
    float emissive  = 0.0f;  // Self-illumination hint for sub-mesh uniform overrides
};

struct SubMeshTag {
    std::string name;
    uint32_t indexStart = 0;
    uint32_t indexCount = 0;
    MaterialSpec material{};
};

// CPU-side procedural mesh kernel (headless-safe for unit testing & merging)
struct MeshData {
    std::vector<Vector3>    positions;
    std::vector<Vector3>    normals;
    std::vector<Vector2>    uvs;
    std::vector<Vector2>    matParams; // x = metallic, y = roughness (uploaded to mesh.texcoords2)
    std::vector<Color>      colors;
    std::vector<uint16_t>   indices;
    std::vector<SubMeshTag> subMeshes;

    void Clear();
    bool Empty() const { return positions.empty() || indices.empty(); }
    size_t TriangleCount() const { return indices.size() / 3; }

    void ApplyMaterial(MaterialSpec spec);
    void Append(const MeshData& other,
                const Matrix& transform,
                const std::string& tagName = "",
                const MaterialSpec* overrideMat = nullptr,
                const Color* overrideTint = nullptr);

    void RecalculateSmoothNormals();
    bool ValidateGeometry(float normalTolerance = 0.05f) const;

    // Allocates buffers with MemAlloc() so UnloadMesh() can safely MemFree()
    Mesh UploadToRaylibMesh() const;
};

using SculptFn = std::function<Vector3(Vector3 unitDir, float radius)>;

namespace ProceduralMesh {

constexpr MaterialSpec kMatSkin    {0.02f, 0.62f, 0.0f};
constexpr MaterialSpec kMatCloth   {0.00f, 0.80f, 0.0f};
constexpr MaterialSpec kMatWood    {0.03f, 0.72f, 0.0f};
constexpr MaterialSpec kMatStone   {0.04f, 0.84f, 0.0f};
constexpr MaterialSpec kMatSteel   {0.88f, 0.22f, 0.0f};
constexpr MaterialSpec kMatGold    {0.92f, 0.24f, 0.0f};
constexpr MaterialSpec kMatGlass   {0.15f, 0.12f, 0.08f};
constexpr MaterialSpec kMatFoliage {0.00f, 0.85f, 0.0f};

// 1. Loop-subdivided icosphere (supports subdivisions = 0..4; 3=1280 tris, 4=5120 tris)
MeshData BuildLoopIcosphere(float radius, int subdivisions, Color color,
                            MaterialSpec mat = kMatSkin, const SculptFn& sculpt = nullptr);

// 2. Parametric superellipsoid & tapered capsule (chibi torsos, limbs, joints, bodies)
MeshData BuildSuperellipsoid(float rx, float ry, float rz, float e1, float e2,
                             int slices, int stacks, Color color, MaterialSpec mat = kMatCloth);

MeshData BuildTaperedCapsule(float rBottom, float rTop, float height,
                             int slices, int rings, Color color, MaterialSpec mat = kMatCloth);

// 3. Lathe-revolved Catmull-Rom spline mesh (32-48 radial segments default = 40)
MeshData BuildLatheCatmullRom(const std::vector<Vector2>& profile,
                              int radialSegs, int samplesPerSeg, Color color,
                              MaterialSpec mat = kMatStone);

// 4. Bicubic Bezier surface patch (flowing capes, banners, future dragon wings)
MeshData BuildCubicBezierPatch(const Vector3 ctrl[4][4], int segsU, int segsV,
                               float thickness, Color color, MaterialSpec mat = kMatCloth);

// Chamfered smooth block, tapered blade, and showcase pedestal helper
MeshData BuildBeveledBox(float width, float height, float depth, float bevel, Color color,
                         MaterialSpec mat = kMatStone);

MeshData BuildSwordBlade(float length, float baseWidth, float thickness,
                         Color bladeColor, Color edgeColor, MaterialSpec mat = kMatSteel);

// Procedural in-RAM textures (zero external PNG files)
Texture2D CreateWhitePixelTexture();
Texture2D CreateChibiFaceTexture(Color irisColor, Color blushColor);
Texture2D CreateMeadowNoiseTexture();

} // namespace ProceduralMesh

} // namespace ec
