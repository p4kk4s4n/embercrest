#include "world/SettlementBuilder.hpp"

#include <cmath>
#include "core/Config.hpp"
#include "render/ProceduralMesh.hpp"

namespace ec {

namespace {

MeshData BuildCottageMesh() {
    MeshData m;
    const Color plaster{234, 224, 202, 255};
    const Color timber{108, 72, 46, 255};
    const Color roof{184, 146, 86, 255};
    const Color stone{128, 124, 120, 255};
    const Color winGlow{255, 214, 118, 255};
    const Color doorCol{112, 68, 42, 255};

    // Foundation plinth
    m.Append(ProceduralMesh::BuildBeveledBox(6.8f, 0.9f, 5.8f, 0.14f, stone, ProceduralMesh::kMatStone),
             MatrixTranslate(0.0f, 0.45f, 0.0f), "CottageBase");
    // Plaster walls
    m.Append(ProceduralMesh::BuildBeveledBox(6.2f, 3.8f, 5.2f, 0.18f, plaster, ProceduralMesh::kMatStone),
             MatrixTranslate(0.0f, 2.75f, 0.0f), "CottageWall");
    // Timber corner posts
    for (float sx : {-3.05f, 3.05f}) {
        for (float sz : {-2.55f, 2.55f}) {
            m.Append(ProceduralMesh::BuildBeveledBox(0.42f, 4.0f, 0.42f, 0.06f, timber, ProceduralMesh::kMatWood),
                     MatrixTranslate(sx, 2.75f, sz), "TimberPost");
        }
    }
    // Curved lathe-turned cozy thatch roof
    std::vector<Vector2> roofProf = {{0.08f, 3.4f}, {1.65f, 2.55f}, {3.65f, 1.05f}, {4.95f, 0.0f}, {0.4f, 0.0f}};
    m.Append(ProceduralMesh::BuildLatheCatmullRom(roofProf, 16, 3, roof, ProceduralMesh::kMatCloth),
             MatrixMultiply(MatrixScale(1.02f, 1.0f, 0.88f), MatrixTranslate(0.0f, 4.45f, 0.0f)), "CottageRoof");
    // Door + glowing amber windows
    m.Append(ProceduralMesh::BuildBeveledBox(1.3f, 2.25f, 0.25f, 0.06f, doorCol, ProceduralMesh::kMatWood),
             MatrixTranslate(0.0f, 1.95f, 2.65f), "Door");
    const MaterialSpec glowMat{0.0f, 0.35f, 0.65f};
    m.Append(ProceduralMesh::BuildBeveledBox(1.05f, 1.05f, 0.22f, 0.06f, winGlow, glowMat),
             MatrixTranslate(-1.85f, 2.75f, 2.63f), "WinL");
    m.Append(ProceduralMesh::BuildBeveledBox(1.05f, 1.05f, 0.22f, 0.06f, winGlow, glowMat),
             MatrixTranslate( 1.85f, 2.75f, 2.63f), "WinR");
    // Stone chimney
    m.Append(ProceduralMesh::BuildBeveledBox(1.1f, 3.4f, 1.1f, 0.12f, stone, ProceduralMesh::kMatStone),
             MatrixTranslate(2.0f, 6.2f, -1.2f), "Chimney");
    return m;
}

MeshData BuildLonghouseMesh() {
    MeshData m;
    const Color plaster{224, 212, 188, 255};
    const Color timber{96, 62, 42, 255};
    const Color roof{86, 108, 134, 255};
    const Color stone{122, 118, 114, 255};
    const Color winGlow{255, 206, 112, 255};

    m.Append(ProceduralMesh::BuildBeveledBox(11.4f, 1.0f, 6.6f, 0.16f, stone, ProceduralMesh::kMatStone),
             MatrixTranslate(0.0f, 0.5f, 0.0f), "LHBase");
    m.Append(ProceduralMesh::BuildBeveledBox(10.8f, 4.4f, 6.0f, 0.20f, plaster, ProceduralMesh::kMatStone),
             MatrixTranslate(0.0f, 3.1f, 0.0f), "LHWall");
    m.Append(ProceduralMesh::BuildBeveledBox(11.8f, 0.6f, 6.8f, 0.10f, timber, ProceduralMesh::kMatWood),
             MatrixTranslate(0.0f, 5.2f, 0.0f), "LHBeam");

    std::vector<Vector2> roofProf = {{0.10f, 3.8f}, {1.8f, 2.8f}, {3.8f, 1.1f}, {4.9f, 0.0f}, {0.3f, 0.0f}};
    m.Append(ProceduralMesh::BuildLatheCatmullRom(roofProf, 16, 3, roof, ProceduralMesh::kMatCloth),
             MatrixMultiply(MatrixScale(1.45f, 1.0f, 0.88f), MatrixTranslate(0.0f, 5.15f, 0.0f)), "LHRoof");

    const MaterialSpec glowMat{0.0f, 0.35f, 0.62f};
    for (float x : {-3.4f, 0.0f, 3.4f}) {
        m.Append(ProceduralMesh::BuildBeveledBox(1.1f, 1.1f, 0.22f, 0.06f, winGlow, glowMat),
                 MatrixTranslate(x, 3.2f, 3.04f), "LHWin");
    }
    return m;
}

MeshData BuildBlacksmithForgeMesh() {
    MeshData m;
    const Color stone{104, 100, 98, 255};
    const Color timber{86, 58, 42, 255};
    const Color hearthGlow{255, 118, 36, 255};
    const Color roof{74, 72, 78, 255};

    m.Append(ProceduralMesh::BuildBeveledBox(7.8f, 0.8f, 6.8f, 0.14f, stone, ProceduralMesh::kMatStone),
             MatrixTranslate(0.0f, 0.4f, 0.0f), "ForgeFloor");
    // Open forge canopy pillars
    for (float sx : {-3.2f, 3.2f}) {
        for (float sz : {-2.6f, 2.6f}) {
            m.Append(ProceduralMesh::BuildBeveledBox(0.55f, 4.2f, 0.55f, 0.08f, timber, ProceduralMesh::kMatWood),
                     MatrixTranslate(sx, 2.8f, sz), "ForgePillar");
        }
    }
    // Slanted dark slate roof
    m.Append(ProceduralMesh::BuildBeveledBox(8.6f, 0.8f, 7.6f, 0.18f, roof, ProceduralMesh::kMatStone),
             MatrixTranslate(0.0f, 5.1f, 0.0f), "ForgeRoof");
    // Stone furnace & tall chimney
    m.Append(ProceduralMesh::BuildBeveledBox(3.4f, 3.6f, 2.8f, 0.2f, stone, ProceduralMesh::kMatStone),
             MatrixTranslate(-1.6f, 2.6f, -1.6f), "Furnace");
    m.Append(ProceduralMesh::BuildTaperedCapsule(1.05f, 0.72f, 5.4f, 12, 3, stone, ProceduralMesh::kMatStone),
             MatrixTranslate(-1.6f, 4.2f, -1.6f), "ForgeStack");
    // Glowing coals
    const MaterialSpec glow{0.0f, 0.4f, 1.35f};
    m.Append(ProceduralMesh::BuildSuperellipsoid(1.05f, 0.65f, 0.65f, 0.7f, 0.7f, 12, 8, hearthGlow, glow),
             MatrixTranslate(-1.6f, 1.8f, -0.3f), "ForgeEmbers");
    // Anvil
    m.Append(ProceduralMesh::BuildBeveledBox(1.1f, 0.9f, 0.65f, 0.08f, {58, 62, 68, 255}, ProceduralMesh::kMatSteel),
             MatrixTranslate(1.8f, 1.25f, 0.7f), "Anvil");
    return m;
}

MeshData BuildWatchtowerMesh() {
    MeshData m;
    const Color wood{118, 82, 52, 255};
    const Color roof{132, 74, 52, 255};
    const Color stone{126, 122, 118, 255};

    // Base plinth
    m.Append(ProceduralMesh::BuildBeveledBox(4.8f, 1.6f, 4.8f, 0.16f, stone, ProceduralMesh::kMatStone),
             MatrixTranslate(0.0f, 0.8f, 0.0f), "WTBase");
    // 4 timber legs
    for (float sx : {-1.85f, 1.85f}) {
        for (float sz : {-1.85f, 1.85f}) {
            m.Append(ProceduralMesh::BuildBeveledBox(0.55f, 8.8f, 0.55f, 0.08f, wood, ProceduralMesh::kMatWood),
                     MatrixTranslate(sx, 5.8f, sz), "WTLeg");
        }
    }
    // Elevated lookout platform & railings
    m.Append(ProceduralMesh::BuildBeveledBox(5.2f, 0.65f, 5.2f, 0.1f, wood, ProceduralMesh::kMatWood),
             MatrixTranslate(0.0f, 9.8f, 0.0f), "WTDeck");
    m.Append(ProceduralMesh::BuildBeveledBox(5.2f, 1.15f, 0.4f, 0.08f, wood, ProceduralMesh::kMatWood),
             MatrixTranslate(0.0f, 10.7f, 2.4f), "WTRailF");
    m.Append(ProceduralMesh::BuildBeveledBox(5.2f, 1.15f, 0.4f, 0.08f, wood, ProceduralMesh::kMatWood),
             MatrixTranslate(0.0f, 10.7f, -2.4f), "WTRailB");
    m.Append(ProceduralMesh::BuildBeveledBox(0.4f, 1.15f, 5.2f, 0.08f, wood, ProceduralMesh::kMatWood),
             MatrixTranslate(-2.4f, 10.7f, 0.0f), "WTRailL");
    m.Append(ProceduralMesh::BuildBeveledBox(0.4f, 1.15f, 5.2f, 0.08f, wood, ProceduralMesh::kMatWood),
             MatrixTranslate( 2.4f, 10.7f, 0.0f), "WTRailR");
    // Roof supports + pointed shingle cap
    for (float sx : {-2.1f, 2.1f}) {
        for (float sz : {-2.1f, 2.1f}) {
            m.Append(ProceduralMesh::BuildBeveledBox(0.32f, 2.8f, 0.32f, 0.04f, wood, ProceduralMesh::kMatWood),
                     MatrixTranslate(sx, 11.4f, sz), "WTRoofPost");
        }
    }
    std::vector<Vector2> capProf = {{0.05f, 2.9f}, {2.0f, 1.4f}, {3.9f, 0.0f}, {0.3f, 0.0f}};
    m.Append(ProceduralMesh::BuildLatheCatmullRom(capProf, 12, 2, roof, ProceduralMesh::kMatCloth),
             MatrixTranslate(0.0f, 12.6f, 0.0f), "WTCap");
    return m;
}

MeshData BuildStablesMesh() {
    MeshData m;
    const Color wood{128, 86, 54, 255};
    const Color hay{226, 194, 98, 255};
    const Color roof{146, 112, 68, 255};

    m.Append(ProceduralMesh::BuildBeveledBox(9.8f, 0.4f, 6.2f, 0.08f, wood, ProceduralMesh::kMatWood),
             MatrixTranslate(0.0f, 0.2f, 0.0f), "StableFloor");
    m.Append(ProceduralMesh::BuildBeveledBox(9.4f, 3.4f, 0.5f, 0.08f, wood, ProceduralMesh::kMatWood),
             MatrixTranslate(0.0f, 2.0f, -2.75f), "StableBack");
    for (float sx : {-4.5f, 0.0f, 4.5f}) {
        m.Append(ProceduralMesh::BuildBeveledBox(0.45f, 3.6f, 0.45f, 0.06f, wood, ProceduralMesh::kMatWood),
                 MatrixTranslate(sx, 2.1f, 2.75f), "StablePost");
        m.Append(ProceduralMesh::BuildBeveledBox(0.45f, 3.6f, 0.45f, 0.06f, wood, ProceduralMesh::kMatWood),
                 MatrixTranslate(sx, 2.1f, -2.75f), "StablePostB");
    }
    m.Append(ProceduralMesh::BuildBeveledBox(10.6f, 0.6f, 7.2f, 0.16f, roof, ProceduralMesh::kMatCloth),
             MatrixMultiply(MatrixRotateX(0.18f), MatrixTranslate(0.0f, 4.0f, 0.0f)), "StableRoof");
    m.Append(ProceduralMesh::BuildSuperellipsoid(1.1f, 0.65f, 0.85f, 0.7f, 0.7f, 10, 6, hay, ProceduralMesh::kMatCloth),
             MatrixTranslate(-2.8f, 0.9f, -1.2f), "HayBale");
    return m;
}

MeshData BuildMarketStallMesh() {
    MeshData m;
    const Color wood{134, 94, 58, 255};
    const Color cloth{196, 76, 68, 255};
    m.Append(ProceduralMesh::BuildBeveledBox(3.8f, 1.15f, 1.8f, 0.08f, wood, ProceduralMesh::kMatWood),
             MatrixTranslate(0.0f, 0.58f, 0.0f), "StallCounter");
    for (float sx : {-1.7f, 1.7f}) {
        m.Append(ProceduralMesh::BuildBeveledBox(0.22f, 2.9f, 0.22f, 0.04f, wood, ProceduralMesh::kMatWood),
                 MatrixTranslate(sx, 1.45f, 0.7f), "StallP1");
        m.Append(ProceduralMesh::BuildBeveledBox(0.22f, 2.9f, 0.22f, 0.04f, wood, ProceduralMesh::kMatWood),
                 MatrixTranslate(sx, 1.45f, -0.7f), "StallP2");
    }
    m.Append(ProceduralMesh::BuildBeveledBox(4.3f, 0.26f, 2.6f, 0.08f, cloth, ProceduralMesh::kMatCloth),
             MatrixMultiply(MatrixRotateX(0.22f), MatrixTranslate(0.0f, 2.95f, 0.0f)), "StallAwning");
    return m;
}

MeshData BuildWellMesh() {
    MeshData m;
    const Color stone{138, 134, 128, 255};
    const Color wood{118, 82, 52, 255};
    const Color water{58, 154, 212, 255};
    std::vector<Vector2> rim = {{1.15f, 0.0f}, {1.35f, 0.6f}, {1.32f, 1.25f}, {0.95f, 1.25f}, {0.92f, 0.2f}};
    m.Append(ProceduralMesh::BuildLatheCatmullRom(rim, 18, 2, stone, ProceduralMesh::kMatStone),
             MatrixIdentity(), "WellBase");
    m.Append(ProceduralMesh::BuildLoopIcosphere(0.92f, 1, water, ProceduralMesh::kMatGlass),
             MatrixMultiply(MatrixScale(1.0f, 0.12f, 1.0f), MatrixTranslate(0.0f, 0.9f, 0.0f)), "WellWater");
    for (float sx : {-1.15f, 1.15f}) {
        m.Append(ProceduralMesh::BuildBeveledBox(0.26f, 2.5f, 0.26f, 0.04f, wood, ProceduralMesh::kMatWood),
                 MatrixTranslate(sx, 2.2f, 0.0f), "WellPost");
    }
    std::vector<Vector2> roof = {{0.05f, 1.1f}, {1.5f, 0.2f}, {1.9f, 0.0f}, {0.2f, 0.0f}};
    m.Append(ProceduralMesh::BuildLatheCatmullRom(roof, 10, 2, {158, 118, 68, 255}, ProceduralMesh::kMatCloth),
             MatrixTranslate(0.0f, 3.25f, 0.0f), "WellRoof");
    return m;
}

MeshData BuildStoneWallSegMesh() {
    MeshData m;
    const Color stone{142, 138, 132, 255};
    m.Append(ProceduralMesh::BuildBeveledBox(11.6f, 6.2f, 2.4f, 0.2f, stone, ProceduralMesh::kMatStone),
             MatrixTranslate(0.0f, 3.1f, 0.0f), "WallBody");
    for (float x = -4.6f; x <= 4.61f; x += 2.3f) {
        m.Append(ProceduralMesh::BuildBeveledBox(1.3f, 1.25f, 2.65f, 0.12f, stone, ProceduralMesh::kMatStone),
                 MatrixTranslate(x, 6.7f, 0.0f), "Merlon");
    }
    return m;
}

MeshData BuildGatehouseMesh() {
    MeshData m;
    const Color stone{138, 134, 128, 255};
    const Color roof{66, 98, 146, 255};
    for (float sx : {-5.2f, 5.2f}) {
        m.Append(ProceduralMesh::BuildBeveledBox(4.2f, 10.6f, 4.4f, 0.22f, stone, ProceduralMesh::kMatStone),
                 MatrixTranslate(sx, 5.3f, 0.0f), "GateTower");
        std::vector<Vector2> cap = {{0.08f, 3.2f}, {2.8f, 0.4f}, {3.2f, 0.0f}, {0.3f, 0.0f}};
        m.Append(ProceduralMesh::BuildLatheCatmullRom(cap, 12, 2, roof, ProceduralMesh::kMatCloth),
                 MatrixTranslate(sx, 10.5f, 0.0f), "GateCap");
    }
    m.Append(ProceduralMesh::BuildBeveledBox(6.8f, 3.6f, 3.2f, 0.2f, stone, ProceduralMesh::kMatStone),
             MatrixTranslate(0.0f, 7.6f, 0.0f), "GateArch");
    return m;
}

MeshData BuildGuildHallMesh() {
    MeshData m;
    const Color stone{220, 212, 198, 255};
    const Color roof{56, 94, 152, 255};
    const Color gold{232, 194, 88, 255};
    m.Append(ProceduralMesh::BuildBeveledBox(13.6f, 6.8f, 9.8f, 0.25f, stone, ProceduralMesh::kMatStone),
             MatrixTranslate(0.0f, 3.4f, 0.0f), "GuildBody");
    std::vector<Vector2> roofProf = {{0.12f, 4.8f}, {2.8f, 3.1f}, {6.4f, 0.4f}, {7.2f, 0.0f}, {0.3f, 0.0f}};
    m.Append(ProceduralMesh::BuildLatheCatmullRom(roofProf, 16, 3, roof, ProceduralMesh::kMatCloth),
             MatrixMultiply(MatrixScale(1.25f, 1.0f, 0.92f), MatrixTranslate(0.0f, 6.7f, 0.0f)), "GuildRoof");
    m.Append(ProceduralMesh::BuildTaperedCapsule(1.6f, 1.2f, 5.0f, 12, 3, stone, ProceduralMesh::kMatStone),
             MatrixTranslate(0.0f, 9.2f, 0.0f), "GuildSpire");
    m.Append(ProceduralMesh::BuildLoopIcosphere(0.85f, 2, gold, ProceduralMesh::kMatGold),
             MatrixTranslate(0.0f, 14.8f, 0.0f), "GuildCrest");
    return m;
}

MeshData BuildDragonRoostMesh() {
    MeshData m;
    const Color stone{146, 144, 152, 255};
    const Color rune{92, 224, 248, 255};
    std::vector<Vector2> deck = {{0.5f, 0.0f}, {14.2f, 0.0f}, {14.6f, 2.2f}, {12.8f, 2.5f}, {0.4f, 2.5f}};
    m.Append(ProceduralMesh::BuildLatheCatmullRom(deck, 32, 2, stone, ProceduralMesh::kMatStone),
             MatrixIdentity(), "RoostDeck");
    const MaterialSpec glow{0.1f, 0.3f, 1.15f};
    std::vector<Vector2> ring = {{9.2f, 2.52f}, {10.1f, 2.52f}, {10.1f, 2.66f}, {9.2f, 2.66f}};
    m.Append(ProceduralMesh::BuildLatheCatmullRom(ring, 32, 2, rune, glow),
             MatrixIdentity(), "RoostRuneRing");
    for (int i = 0; i < 6; ++i) {
        const float a = static_cast<float>(i) * (kTwoPi / 6.0f);
        const Matrix x = MatrixFromPosYawScale({std::cos(a) * 12.6f, 2.4f, std::sin(a) * 12.6f}, -a, {1.0f, 1.0f, 1.0f});
        m.Append(ProceduralMesh::BuildTaperedCapsule(0.85f, 0.55f, 4.8f, 8, 2, stone, ProceduralMesh::kMatStone), x, "RoostPillar");
        m.Append(ProceduralMesh::BuildLoopIcosphere(0.65f, 1, rune, glow),
                 MatrixTranslate(std::cos(a) * 12.6f, 7.6f, std::sin(a) * 12.6f), "RoostOrb");
    }
    return m;
}

MeshData BuildVillageCampfireMesh() {
    MeshData m;
    const Color log{96, 62, 38, 255};
    const Color stone{118, 114, 112, 255};
    const Color fire{255, 162, 48, 255};
    for (int i = 0; i < 6; ++i) {
        const float a = static_cast<float>(i) * (kTwoPi / 6.0f);
        m.Append(ProceduralMesh::BuildLoopIcosphere(0.32f, 1, stone, ProceduralMesh::kMatStone),
                 MatrixTranslate(std::cos(a) * 1.15f, 0.22f, std::sin(a) * 1.15f), "FireRock");
    }
    m.Append(ProceduralMesh::BuildBeveledBox(1.8f, 0.26f, 0.26f, 0.06f, log, ProceduralMesh::kMatWood),
             MatrixMultiply(MatrixRotateY(0.5f), MatrixTranslate(0.0f, 0.22f, 0.0f)), "Log1");
    m.Append(ProceduralMesh::BuildBeveledBox(1.8f, 0.26f, 0.26f, 0.06f, log, ProceduralMesh::kMatWood),
             MatrixMultiply(MatrixRotateY(-0.9f), MatrixTranslate(0.0f, 0.26f, 0.0f)), "Log2");
    const MaterialSpec glow{0.0f, 0.3f, 1.45f};
    std::vector<Vector2> flame = {{0.04f, 1.65f}, {0.42f, 0.72f}, {0.65f, 0.1f}, {0.1f, 0.0f}};
    m.Append(ProceduralMesh::BuildLatheCatmullRom(flame, 10, 2, fire, glow),
             MatrixTranslate(0.0f, 0.22f, 0.0f), "Flame");
    return m;
}

MeshData BuildPaddockFenceMesh() {
    MeshData m;
    const Color wood{134, 96, 62, 255};
    for (float sx : {-3.6f, 0.0f, 3.6f}) {
        m.Append(ProceduralMesh::BuildBeveledBox(0.32f, 1.6f, 0.32f, 0.05f, wood, ProceduralMesh::kMatWood),
                 MatrixTranslate(sx, 0.8f, 0.0f), "FencePost");
    }
    m.Append(ProceduralMesh::BuildBeveledBox(7.4f, 0.22f, 0.18f, 0.04f, wood, ProceduralMesh::kMatWood),
             MatrixTranslate(0.0f, 0.65f, 0.0f), "Rail1");
    m.Append(ProceduralMesh::BuildBeveledBox(7.4f, 0.22f, 0.18f, 0.04f, wood, ProceduralMesh::kMatWood),
             MatrixTranslate(0.0f, 1.25f, 0.0f), "Rail2");
    return m;
}

MeshData BuildBannerMesh() {
    MeshData m;
    const Color pole{92, 66, 46, 255};
    const Color cloth{44, 118, 206, 255};
    m.Append(ProceduralMesh::BuildTaperedCapsule(0.14f, 0.10f, 5.2f, 8, 2, pole, ProceduralMesh::kMatWood),
             MatrixIdentity(), "BannerPole");
    Vector3 ctrl[4][4];
    for (int r = 0; r < 4; ++r) {
        for (int c = 0; c < 4; ++c) {
            const float u = static_cast<float>(r) / 3.0f;
            const float v = static_cast<float>(c) / 3.0f;
            ctrl[r][c] = {v * 2.1f, 4.8f - u * 1.45f, std::sin(v * kPi) * 0.16f};
        }
    }
    m.Append(ProceduralMesh::BuildCubicBezierPatch(ctrl, 6, 6, 0.06f, cloth, ProceduralMesh::kMatCloth),
             MatrixIdentity(), "BannerCloth");
    return m;
}

void AddBuilding(Settlement& s, const WorldGen& world, BuildingKind kind,
                 float x, float z, float yaw, float scale, Color tint = WHITE,
                 float halfCollider = 0.0f, float colliderH = 4.5f) {
    const float y = world.SampleHeight(x, z);
    s.buildings.push_back({{x, y, z}, yaw, scale, kind, tint});
    if (halfCollider > 0.05f) {
        const float r = halfCollider * scale;
        s.colliders.push_back({{x - r, y, z - r}, {x + r, y + colliderH * scale, z + r}});
    }
}

} // namespace

void SettlementBuilder::PopulateHamlet(Settlement& s, const WorldGen& world, Rng& rng) {
    const Color roofA{196, 152, 86, 255};
    const Color roofB{156, 112, 74, 255};
    AddBuilding(s, world, BuildingKind::Campfire, s.center.x, s.center.z, 0.0f, 1.0f);
    AddBuilding(s, world, BuildingKind::Well, s.center.x + 6.5f, s.center.z - 4.0f, 0.0f, 1.0f, WHITE, 1.3f, 2.8f);
    for (int i = 0; i < 4; ++i) {
        const float ang = static_cast<float>(i) * (kTwoPi / 4.0f) + rng.Range(-0.22f, 0.22f);
        const float dist = rng.Range(15.0f, 21.0f);
        const float bx = s.center.x + std::cos(ang) * dist;
        const float bz = s.center.z + std::sin(ang) * dist;
        AddBuilding(s, world, BuildingKind::Cottage, bx, bz, -ang - kPi * 0.5f,
                    rng.Range(0.95f, 1.15f), (i % 2 == 0) ? roofA : roofB, 3.2f, 5.2f);
    }
    AddBuilding(s, world, BuildingKind::PaddockFence, s.center.x - 16.0f, s.center.z + 12.0f, 0.4f, 1.0f);
    AddBuilding(s, world, BuildingKind::PaddockFence, s.center.x - 9.0f, s.center.z + 15.0f, 0.4f, 1.0f);
}

void SettlementBuilder::PopulateMarketVillage(Settlement& s, const WorldGen& world, Rng& rng) {
    AddBuilding(s, world, BuildingKind::Well, s.center.x, s.center.z, 0.0f, 1.05f, WHITE, 1.4f, 3.0f);
    AddBuilding(s, world, BuildingKind::BlacksmithForge, s.center.x + 17.0f, s.center.z - 8.0f, -1.2f, 1.05f, WHITE, 3.6f, 5.2f);
    AddBuilding(s, world, BuildingKind::Stables, s.center.x - 19.0f, s.center.z + 6.0f, 1.1f, 1.0f, WHITE, 4.0f, 4.2f);
    AddBuilding(s, world, BuildingKind::Watchtower, s.center.x + 22.0f, s.center.z + 18.0f, -0.8f, 1.0f, WHITE, 2.4f, 11.0f);
    AddBuilding(s, world, BuildingKind::Longhouse, s.center.x, s.center.z - 22.0f, 0.0f, 1.05f, WHITE, 5.2f, 6.2f);
    AddBuilding(s, world, BuildingKind::MarketStall, s.center.x - 6.5f, s.center.z + 7.5f, 0.35f, 1.0f);
    AddBuilding(s, world, BuildingKind::MarketStall, s.center.x + 7.5f, s.center.z + 8.0f, -0.35f, 1.0f);
    for (int i = 0; i < 4; ++i) {
        const float ang = static_cast<float>(i) * (kTwoPi / 4.0f) + 0.55f + rng.Range(-0.14f, 0.14f);
        const float bx = s.center.x + std::cos(ang) * 28.0f;
        const float bz = s.center.z + std::sin(ang) * 28.0f;
        AddBuilding(s, world, BuildingKind::Cottage, bx, bz, -ang - kPi * 0.5f, 1.05f, WHITE, 3.2f, 5.2f);
    }
    AddBuilding(s, world, BuildingKind::Banner, s.center.x - 4.0f, s.center.z + 24.0f, 0.0f, 1.0f);
    AddBuilding(s, world, BuildingKind::Banner, s.center.x + 4.0f, s.center.z + 24.0f, 0.0f, 1.0f);
}

void SettlementBuilder::PopulateWalledBastion(Settlement& s, const WorldGen& world, Rng& rng) {
    (void)rng;
    AddBuilding(s, world, BuildingKind::GuildHall, s.center.x, s.center.z - 18.0f, 0.0f, 1.15f, WHITE, 6.8f, 9.0f);
    AddBuilding(s, world, BuildingKind::Well, s.center.x, s.center.z + 4.0f, 0.0f, 1.25f, WHITE, 1.6f, 3.0f);
    AddBuilding(s, world, BuildingKind::BlacksmithForge, s.center.x + 24.0f, s.center.z - 4.0f, -1.5f, 1.1f, WHITE, 3.8f, 5.2f);
    AddBuilding(s, world, BuildingKind::Stables, s.center.x - 24.0f, s.center.z + 8.0f, 1.5f, 1.05f, WHITE, 4.2f, 4.2f);
    AddBuilding(s, world, BuildingKind::MarketStall, s.center.x - 8.5f, s.center.z + 12.0f, 0.2f, 1.0f);
    AddBuilding(s, world, BuildingKind::MarketStall, s.center.x + 8.5f, s.center.z + 12.0f, -0.2f, 1.0f);
    AddBuilding(s, world, BuildingKind::MarketStall, s.center.x - 14.0f, s.center.z - 8.0f, 1.2f, 1.0f);
    for (int i = 0; i < 6; ++i) {
        const float ang = static_cast<float>(i) * (kTwoPi / 6.0f) + 0.25f;
        AddBuilding(s, world, BuildingKind::Cottage,
                    s.center.x + std::cos(ang) * 34.0f,
                    s.center.z + std::sin(ang) * 34.0f,
                    -ang - kPi * 0.5f, 1.08f, WHITE, 3.4f, 5.4f);
    }
    // Walled town perimeter & arched gatehouse facing SW road
    const float wallR = 49.0f;
    for (int i = 0; i < 16; ++i) {
        const float ang = static_cast<float>(i) * (kTwoPi / 16.0f);
        const float wx = s.center.x + std::cos(ang) * wallR;
        const float wz = s.center.z + std::sin(ang) * wallR;
        const float yaw = -ang + kPi * 0.5f;
        if (i == 6) {
            AddBuilding(s, world, BuildingKind::Gatehouse, wx, wz, yaw, 1.15f, WHITE, 2.0f, 10.0f);
        } else {
            AddBuilding(s, world, BuildingKind::StoneWallSeg, wx, wz, yaw, 1.08f, WHITE, 2.6f, 6.5f);
        }
    }
    AddBuilding(s, world, BuildingKind::Watchtower, s.center.x - 35.0f, s.center.z - 35.0f, 0.7f, 1.1f, WHITE, 2.6f, 11.0f);
    AddBuilding(s, world, BuildingKind::Watchtower, s.center.x + 35.0f, s.center.z - 35.0f, -0.7f, 1.1f, WHITE, 2.6f, 11.0f);
    AddBuilding(s, world, BuildingKind::Banner, s.center.x - 5.0f, s.center.z + 24.0f, 0.0f, 1.15f);
    AddBuilding(s, world, BuildingKind::Banner, s.center.x + 5.0f, s.center.z + 24.0f, 0.0f, 1.15f);
}

void SettlementBuilder::PopulateSkyCragSanctuary(Settlement& s, const WorldGen& world, Rng& rng) {
    (void)rng;
    // Elevated Dragon Roost platform (pre-wired for Phase 6 dragon flight/taming!)
    dragonRoostPos_ = {s.center.x, world.SampleHeight(s.center.x, s.center.z - 16.0f) + 2.5f, s.center.z - 16.0f};
    AddBuilding(s, world, BuildingKind::DragonRoost, s.center.x, s.center.z - 16.0f, 0.0f, 1.0f);
    AddBuilding(s, world, BuildingKind::GuildHall, s.center.x, s.center.z + 18.0f, kPi, 1.1f, WHITE, 6.4f, 8.5f);
    AddBuilding(s, world, BuildingKind::BlacksmithForge, s.center.x + 26.0f, s.center.z + 6.0f, -1.6f, 1.0f, WHITE, 3.6f, 5.2f);
    AddBuilding(s, world, BuildingKind::Stables, s.center.x - 26.0f, s.center.z + 6.0f, 1.6f, 1.0f, WHITE, 4.0f, 4.2f);
    for (int i = 0; i < 6; ++i) {
        const float ang = static_cast<float>(i) * (kTwoPi / 6.0f);
        AddBuilding(s, world, BuildingKind::Cottage,
                    s.center.x + std::cos(ang) * 35.0f,
                    s.center.z + std::sin(ang) * 35.0f,
                    -ang - kPi * 0.5f, 1.0f, {128, 178, 224, 255}, 3.2f, 5.2f);
    }
    AddBuilding(s, world, BuildingKind::Watchtower, s.center.x - 38.0f, s.center.z - 22.0f, 0.5f, 1.1f, WHITE, 2.5f, 11.0f);
    AddBuilding(s, world, BuildingKind::Watchtower, s.center.x + 38.0f, s.center.z - 22.0f, -0.5f, 1.1f, WHITE, 2.5f, 11.0f);
    AddBuilding(s, world, BuildingKind::Banner, s.center.x - 10.0f, s.center.z + 2.0f, 0.0f, 1.2f);
    AddBuilding(s, world, BuildingKind::Banner, s.center.x + 10.0f, s.center.z + 2.0f, 0.0f, 1.2f);
}

void SettlementBuilder::BuildLayout(WorldGen& world) {
    settlements_.clear();
    Rng rng(world.Seed() ^ 0x5E771E2026ULL);

    struct Def {
        const char* name;
        SettlementTier tier;
        float x;
        float z;
        float innerR;
        float outerR;
        float targetH;
    };

    // Exactly 9 settlements across 3 tiers (4 Hamlets + 3 Market Villages + 2 Major Hubs)
    const Def defs[9] = {
        // 4 Small Hamlets (outer / mid map)
        {"Willowbrook",        SettlementTier::SmallHamlet,      -780.0f,   820.0f, 28.0f, 62.0f,  4.0f},
        {"Brambleford",        SettlementTier::SmallHamlet,      -340.0f,  1120.0f, 28.0f, 62.0f,  3.8f},
        {"Misty Hollow",       SettlementTier::SmallHamlet,       420.0f,  1060.0f, 28.0f, 62.0f,  5.2f},
        {"Pinecrest",          SettlementTier::SmallHamlet,      -960.0f,   120.0f, 28.0f, 62.0f,  8.5f},
        // 3 Medium Market Villages (mid map)
        {"Rivercross Market",  SettlementTier::MediumMarket,     -260.0f,   360.0f, 40.0f, 82.0f,  5.0f},
        {"Ironvale",           SettlementTier::MediumMarket,      620.0f,   180.0f, 40.0f, 82.0f,  7.5f},
        {"Goldwheat Crossing", SettlementTier::MediumMarket,      220.0f,  -460.0f, 40.0f, 82.0f, 10.5f},
        // 2 Major Hubs
        {"Sunspire Bastion",   SettlementTier::WalledBastion,     180.0f,   160.0f, 58.0f, 108.0f, 6.2f},
        {"Sky-Crag Sanctuary", SettlementTier::SkyCragSanctuary, -720.0f,  -680.0f, 54.0f, 104.0f, 28.0f}
    };

    // First pass: register flattened plateaus for every village
    for (const auto& d : defs) {
        world.RegisterPlateau({d.x, d.z}, d.innerR, d.outerR, d.targetH);
    }

    // Connect villages & Stronghold approach with Catmull-Rom spline roads
    world.AddRoadSpline({{OAKHAVEN_WORLD_X, OAKHAVEN_WORLD_Z}, {-780.0f, 820.0f}, {-260.0f, 360.0f}, {180.0f, 160.0f}}, 4.8f, false);
    world.AddRoadSpline({{OAKHAVEN_WORLD_X, OAKHAVEN_WORLD_Z}, {-340.0f, 1120.0f}, {420.0f, 1060.0f}, {620.0f, 180.0f}}, 4.5f, false);
    world.AddRoadSpline({{-780.0f, 820.0f}, {-960.0f, 120.0f}, {-720.0f, -680.0f}, {220.0f, -460.0f}}, 4.4f, false);
    world.AddRoadSpline({{180.0f, 160.0f}, {620.0f, 180.0f}, {860.0f, -380.0f}, {STRONGHOLD_WORLD_X - 140.0f, STRONGHOLD_WORLD_Z + 140.0f}}, 5.4f, true);
    world.AddRoadSpline({{180.0f, 160.0f}, {220.0f, -460.0f}, {760.0f, -860.0f}, {STRONGHOLD_WORLD_X - 140.0f, STRONGHOLD_WORLD_Z + 140.0f}}, 5.2f, true);

    // Second pass: populate village structures at exact plateau heights
    for (int i = 0; i < 9; ++i) {
        const auto& d = defs[i];
        Settlement s;
        s.id = i;
        s.name = d.name;
        s.tier = d.tier;
        s.center = {d.x, world.SampleHeight(d.x, d.z), d.z};
        s.radius = d.innerR + 18.0f;
        s.discovered = (i == 0); // Nearest hamlet Willowbrook starts visible on map

        switch (d.tier) {
            case SettlementTier::SmallHamlet:      PopulateHamlet(s, world, rng); break;
            case SettlementTier::MediumMarket:     PopulateMarketVillage(s, world, rng); break;
            case SettlementTier::WalledBastion:    PopulateWalledBastion(s, world, rng); break;
            case SettlementTier::SkyCragSanctuary: PopulateSkyCragSanctuary(s, world, rng); break;
        }
        settlements_.push_back(std::move(s));
    }
}

void SettlementBuilder::InitGpuResources() {
    if (gpuReady_) return;
    cottageMesh_     = BuildCottageMesh().UploadToRaylibMesh();
    longhouseMesh_   = BuildLonghouseMesh().UploadToRaylibMesh();
    forgeMesh_       = BuildBlacksmithForgeMesh().UploadToRaylibMesh();
    watchtowerMesh_  = BuildWatchtowerMesh().UploadToRaylibMesh();
    stablesMesh_     = BuildStablesMesh().UploadToRaylibMesh();
    marketStallMesh_ = BuildMarketStallMesh().UploadToRaylibMesh();
    wellMesh_        = BuildWellMesh().UploadToRaylibMesh();
    stoneWallMesh_   = BuildStoneWallSegMesh().UploadToRaylibMesh();
    gatehouseMesh_   = BuildGatehouseMesh().UploadToRaylibMesh();
    guildHallMesh_   = BuildGuildHallMesh().UploadToRaylibMesh();
    dragonRoostMesh_ = BuildDragonRoostMesh().UploadToRaylibMesh();
    campfireMesh_    = BuildVillageCampfireMesh().UploadToRaylibMesh();
    fenceMesh_       = BuildPaddockFenceMesh().UploadToRaylibMesh();
    bannerMesh_      = BuildBannerMesh().UploadToRaylibMesh();
    gpuReady_ = true;
}

void SettlementBuilder::Shutdown() {
    if (!gpuReady_) return;
    auto unload = [](Mesh& m) { if (m.vertexCount > 0) UnloadMesh(m); m = {}; };
    unload(cottageMesh_);
    unload(longhouseMesh_);
    unload(forgeMesh_);
    unload(watchtowerMesh_);
    unload(stablesMesh_);
    unload(marketStallMesh_);
    unload(wellMesh_);
    unload(stoneWallMesh_);
    unload(gatehouseMesh_);
    unload(guildHallMesh_);
    unload(dragonRoostMesh_);
    unload(campfireMesh_);
    unload(fenceMesh_);
    unload(bannerMesh_);
    gpuReady_ = false;
}

std::string SettlementBuilder::UpdateDiscovery(Vector3 playerPos) {
    for (auto& s : settlements_) {
        if (!s.discovered && Dist2D(playerPos.x, playerPos.z, s.center.x, s.center.z) <= s.radius + 26.0f) {
            s.discovered = true;
            return s.name;
        }
    }
    return {};
}

int SettlementBuilder::DiscoveredCount() const {
    int c = 0;
    for (const auto& s : settlements_) if (s.discovered) ++c;
    return c;
}

void SettlementBuilder::GatherNearbyColliders(Vector3 playerPos, float maxDist, std::vector<ColliderAABB>& outBoxes) const {
    for (const auto& s : settlements_) {
        if (Dist2D(playerPos.x, playerPos.z, s.center.x, s.center.z) > maxDist + s.radius) continue;
        for (const auto& b : s.colliders) outBoxes.push_back(b);
    }
}

void SettlementBuilder::Render(RenderPass pass, ShaderPipeline& pipeline, Vector3 focusPos, float globalTime,
                               const Texture2D* cottageTex, const Texture2D* cobbleTex) const {
    if (!gpuReady_) return;
    (void)globalTime;
    for (const auto& s : settlements_) {
        if (Dist2D(focusPos.x, focusPos.z, s.center.x, s.center.z) > BUILDING_DRAW_DIST + s.radius) continue;
        for (const auto& b : s.buildings) {
            const Mesh* mesh = nullptr;
            switch (b.kind) {
                case BuildingKind::Cottage:         mesh = &cottageMesh_; break;
                case BuildingKind::Longhouse:       mesh = &longhouseMesh_; break;
                case BuildingKind::BlacksmithForge: mesh = &forgeMesh_; break;
                case BuildingKind::Watchtower:      mesh = &watchtowerMesh_; break;
                case BuildingKind::Stables:         mesh = &stablesMesh_; break;
                case BuildingKind::MarketStall:     mesh = &marketStallMesh_; break;
                case BuildingKind::Well:            mesh = &wellMesh_; break;
                case BuildingKind::StoneWallSeg:    mesh = &stoneWallMesh_; break;
                case BuildingKind::Gatehouse:       mesh = &gatehouseMesh_; break;
                case BuildingKind::GuildHall:       mesh = &guildHallMesh_; break;
                case BuildingKind::DragonRoost:     mesh = &dragonRoostMesh_; break;
                case BuildingKind::Campfire:        mesh = &campfireMesh_; break;
                case BuildingKind::PaddockFence:    mesh = &fenceMesh_; break;
                case BuildingKind::Banner:          mesh = &bannerMesh_; break;
                default: break;
            }
            if (!mesh || mesh->vertexCount == 0) continue;
            const Texture2D* texOv = nullptr;
            switch (b.kind) {
                case BuildingKind::Cottage:
                case BuildingKind::Longhouse:
                case BuildingKind::Stables:
                case BuildingKind::GuildHall:
                    texOv = cottageTex;
                    break;
                case BuildingKind::StoneWallSeg:
                case BuildingKind::Gatehouse:
                case BuildingKind::Well:
                case BuildingKind::Watchtower:
                case BuildingKind::DragonRoost:
                    texOv = cobbleTex;
                    break;
                default:
                    break;
            }
            pipeline.DrawMeshPart(pass, *mesh,
                                  MatrixFromPosYawScale(b.pos, b.yaw, {b.scale, b.scale, b.scale}),
                                  b.tint, nullptr, texOv);
        }
    }
}

} // namespace ec
