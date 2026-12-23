#include "world/CampBuilder.hpp"

#include <cmath>
#include "core/Config.hpp"
#include "render/ProceduralMesh.hpp"

namespace ec {

namespace {

MeshData BuildWarTentMesh() {
    MeshData m;
    const Color canvas{146, 56, 52, 255};
    const Color trim{74, 52, 46, 255};
    const Color pole{92, 66, 46, 255};
    std::vector<Vector2> prof = {{0.08f, 4.4f}, {1.6f, 2.8f}, {3.6f, 0.4f}, {3.9f, 0.0f}, {0.3f, 0.0f}};
    m.Append(ProceduralMesh::BuildLatheCatmullRom(prof, 10, 2, canvas, ProceduralMesh::kMatCloth),
             MatrixIdentity(), "TentCanopy");
    m.Append(ProceduralMesh::BuildTaperedCapsule(0.18f, 0.14f, 5.2f, 8, 2, pole, ProceduralMesh::kMatWood),
             MatrixIdentity(), "TentPole");
    m.Append(ProceduralMesh::BuildBeveledBox(1.8f, 2.1f, 0.25f, 0.04f, trim, ProceduralMesh::kMatCloth),
             MatrixTranslate(0.0f, 1.05f, 3.05f), "TentFlap");
    return m;
}

MeshData BuildPalisadeWallMesh() {
    MeshData m;
    const Color wood{106, 72, 46, 255};
    for (int i = -4; i <= 4; ++i) {
        const float x = static_cast<float>(i) * 0.92f;
        const float h = 4.2f + ((i % 2 == 0) ? 0.55f : 0.0f);
        m.Append(ProceduralMesh::BuildTaperedCapsule(0.42f, 0.12f, h, 8, 2, wood, ProceduralMesh::kMatWood),
                 MatrixTranslate(x, 0.0f, 0.0f), "Stake");
    }
    m.Append(ProceduralMesh::BuildBeveledBox(8.6f, 0.45f, 0.35f, 0.06f, {82, 56, 38, 255}, ProceduralMesh::kMatWood),
             MatrixTranslate(0.0f, 2.4f, 0.32f), "CrossBeam");
    return m;
}

MeshData BuildSpikedBarricadeMesh() {
    MeshData m;
    const Color wood{98, 66, 42, 255};
    const Color iron{64, 62, 68, 255};
    m.Append(ProceduralMesh::BuildBeveledBox(4.8f, 0.4f, 0.4f, 0.06f, wood, ProceduralMesh::kMatWood),
             MatrixTranslate(0.0f, 0.65f, 0.0f), "BarRail");
    for (float x : {-1.9f, -0.65f, 0.65f, 1.9f}) {
        m.Append(ProceduralMesh::BuildTaperedCapsule(0.18f, 0.03f, 2.6f, 8, 2, wood, ProceduralMesh::kMatWood),
                 MatrixMultiply(MatrixRotateX(0.72f), MatrixTranslate(x, 0.25f, 0.2f)), "Spike");
        m.Append(ProceduralMesh::BuildTaperedCapsule(0.14f, 0.02f, 0.6f, 6, 2, iron, ProceduralMesh::kMatSteel),
                 MatrixMultiply(MatrixRotateX(0.72f), MatrixTranslate(x, 1.75f, 1.48f)), "Tip");
    }
    return m;
}

MeshData BuildTrainingDummyMesh() {
    MeshData m;
    const Color wood{108, 76, 48, 255};
    const Color straw{212, 182, 114, 255};
    m.Append(ProceduralMesh::BuildTaperedCapsule(0.16f, 0.14f, 2.1f, 8, 2, wood, ProceduralMesh::kMatWood),
             MatrixIdentity(), "DummyPost");
    m.Append(ProceduralMesh::BuildBeveledBox(1.5f, 0.18f, 0.18f, 0.04f, wood, ProceduralMesh::kMatWood),
             MatrixTranslate(0.0f, 1.55f, 0.0f), "DummyArm");
    m.Append(ProceduralMesh::BuildSuperellipsoid(0.36f, 0.48f, 0.28f, 0.8f, 0.8f, 10, 8, straw, ProceduralMesh::kMatCloth),
             MatrixTranslate(0.0f, 1.45f, 0.0f), "DummyTorso");
    m.Append(ProceduralMesh::BuildLoopIcosphere(0.28f, 2, straw, ProceduralMesh::kMatCloth),
             MatrixTranslate(0.0f, 2.15f, 0.0f), "DummyHead");
    return m;
}

MeshData BuildBrazierMesh() {
    MeshData m;
    const Color iron{54, 48, 56, 255};
    const Color fire{255, 138, 32, 255};
    m.Append(ProceduralMesh::BuildTaperedCapsule(0.38f, 0.62f, 1.9f, 10, 2, iron, ProceduralMesh::kMatSteel),
             MatrixIdentity(), "BrazierStand");
    std::vector<Vector2> bowl = {{0.2f, 1.7f}, {1.05f, 2.05f}, {1.12f, 2.35f}, {0.82f, 2.25f}, {0.15f, 1.85f}};
    m.Append(ProceduralMesh::BuildLatheCatmullRom(bowl, 14, 2, iron, ProceduralMesh::kMatSteel),
             MatrixIdentity(), "BrazierBowl");
    const MaterialSpec glow{0.0f, 0.3f, 1.55f};
    std::vector<Vector2> flame = {{0.06f, 1.95f}, {0.62f, 0.95f}, {0.88f, 0.2f}, {0.12f, 0.0f}};
    m.Append(ProceduralMesh::BuildLatheCatmullRom(flame, 10, 2, fire, glow),
             MatrixTranslate(0.0f, 2.15f, 0.0f), "BrazierFlame");
    return m;
}

MeshData BuildLootChestMesh() {
    MeshData m;
    const Color wood{112, 68, 38, 255};
    const Color gold{242, 202, 82, 255};
    m.Append(ProceduralMesh::BuildBeveledBox(1.85f, 0.95f, 1.15f, 0.12f, wood, ProceduralMesh::kMatWood),
             MatrixTranslate(0.0f, 0.48f, 0.0f), "ChestBase");
    m.Append(ProceduralMesh::BuildSuperellipsoid(0.96f, 0.42f, 0.60f, 0.65f, 0.65f, 12, 8, wood, ProceduralMesh::kMatWood),
             MatrixTranslate(0.0f, 1.05f, 0.0f), "ChestLid");
    const MaterialSpec gGlow{0.92f, 0.20f, 0.45f};
    m.Append(ProceduralMesh::BuildBeveledBox(1.94f, 0.18f, 1.24f, 0.04f, gold, gGlow),
             MatrixTranslate(0.0f, 0.92f, 0.0f), "ChestTrim");
    m.Append(ProceduralMesh::BuildBeveledBox(0.32f, 0.38f, 0.18f, 0.04f, gold, gGlow),
             MatrixTranslate(0.0f, 0.85f, 0.64f), "ChestLock");
    return m;
}

MeshData BuildCampWatchtowerMesh() {
    MeshData m;
    const Color wood{94, 62, 42, 255};
    const Color iron{58, 52, 58, 255};
    for (float sx : {-1.8f, 1.8f}) {
        for (float sz : {-1.8f, 1.8f}) {
            m.Append(ProceduralMesh::BuildBeveledBox(0.55f, 9.2f, 0.55f, 0.08f, wood, ProceduralMesh::kMatWood),
                     MatrixTranslate(sx, 4.6f, sz), "CWTLeg");
        }
    }
    m.Append(ProceduralMesh::BuildBeveledBox(5.0f, 0.6f, 5.0f, 0.1f, wood, ProceduralMesh::kMatWood),
             MatrixTranslate(0.0f, 9.2f, 0.0f), "CWTDeck");
    m.Append(ProceduralMesh::BuildBeveledBox(5.0f, 1.1f, 0.4f, 0.08f, wood, ProceduralMesh::kMatWood),
             MatrixTranslate(0.0f, 10.1f, 2.3f), "CWTFront");
    m.Append(ProceduralMesh::BuildBeveledBox(5.0f, 1.1f, 0.4f, 0.08f, wood, ProceduralMesh::kMatWood),
             MatrixTranslate(0.0f, 10.1f, -2.3f), "CWTBack");
    std::vector<Vector2> roof = {{0.05f, 2.7f}, {2.2f, 1.1f}, {3.8f, 0.0f}, {0.3f, 0.0f}};
    m.Append(ProceduralMesh::BuildLatheCatmullRom(roof, 8, 2, iron, ProceduralMesh::kMatStone),
             MatrixTranslate(0.0f, 12.2f, 0.0f), "CWTRoof");
    for (float sx : {-2.0f, 2.0f}) {
        for (float sz : {-2.0f, 2.0f}) {
            m.Append(ProceduralMesh::BuildBeveledBox(0.28f, 2.6f, 0.28f, 0.04f, wood, ProceduralMesh::kMatWood),
                     MatrixTranslate(sx, 11.0f, sz), "CWTP");
        }
    }
    return m;
}

MeshData BuildObsidianWallMesh() {
    MeshData m;
    const Color obsidian{56, 52, 60, 255};
    const Color lava{255, 108, 28, 255};
    m.Append(ProceduralMesh::BuildBeveledBox(16.0f, 9.5f, 3.8f, 0.3f, obsidian, ProceduralMesh::kMatStone),
             MatrixTranslate(0.0f, 4.75f, 0.0f), "ObsWall");
    for (float x = -6.5f; x <= 6.51f; x += 3.25f) {
        m.Append(ProceduralMesh::BuildBeveledBox(1.8f, 2.1f, 4.1f, 0.16f, obsidian, ProceduralMesh::kMatStone),
                 MatrixTranslate(x, 10.4f, 0.0f), "ObsMerlon");
        m.Append(ProceduralMesh::BuildTaperedCapsule(0.45f, 0.06f, 1.8f, 6, 2, {38, 34, 42, 255}, ProceduralMesh::kMatSteel),
                 MatrixTranslate(x, 11.2f, 0.0f), "ObsSpike");
    }
    // Glowing lava vein along outer stone
    const MaterialSpec glow{0.0f, 0.3f, 1.55f};
    m.Append(ProceduralMesh::BuildBeveledBox(0.42f, 5.2f, 4.0f, 0.06f, lava, glow),
             MatrixMultiply(MatrixRotateZ(0.28f), MatrixTranslate(-3.2f, 3.2f, 0.0f)), "LavaVein");
    return m;
}

MeshData BuildObsidianTowerMesh() {
    MeshData m;
    const Color obsidian{52, 48, 58, 255};
    const Color fire{255, 128, 28, 255};
    m.Append(ProceduralMesh::BuildTaperedCapsule(5.4f, 4.6f, 15.0f, 12, 4, obsidian, ProceduralMesh::kMatStone),
             MatrixIdentity(), "TowerBody");
    m.Append(ProceduralMesh::BuildTaperedCapsule(5.6f, 5.8f, 2.4f, 12, 2, {42, 38, 48, 255}, ProceduralMesh::kMatStone),
             MatrixTranslate(0.0f, 13.8f, 0.0f), "TowerCrown");
    for (int i = 0; i < 8; ++i) {
        const float a = static_cast<float>(i) * (kTwoPi / 8.0f);
        m.Append(ProceduralMesh::BuildTaperedCapsule(0.75f, 0.12f, 3.0f, 6, 2, {38, 34, 42, 255}, ProceduralMesh::kMatSteel),
                 MatrixTranslate(std::cos(a) * 5.0f, 15.8f, std::sin(a) * 5.0f), "TowerHorn");
    }
    const MaterialSpec glow{0.0f, 0.3f, 1.65f};
    std::vector<Vector2> flame = {{0.12f, 5.2f}, {2.4f, 2.4f}, {3.6f, 0.3f}, {0.3f, 0.0f}};
    m.Append(ProceduralMesh::BuildLatheCatmullRom(flame, 12, 2, fire, glow),
             MatrixTranslate(0.0f, 15.4f, 0.0f), "TowerFire");
    return m;
}

MeshData BuildSealedRuneGateMesh() {
    MeshData m;
    const Color obsidian{48, 44, 54, 255};
    const Color magma{255, 92, 24, 255};
    // Twin arched pillars + wolf keystone
    for (float sx : {-6.2f, 6.2f}) {
        m.Append(ProceduralMesh::BuildBeveledBox(3.8f, 13.5f, 4.8f, 0.25f, obsidian, ProceduralMesh::kMatStone),
                 MatrixTranslate(sx, 6.75f, 0.0f), "GatePillar");
    }
    m.Append(ProceduralMesh::BuildBeveledBox(10.0f, 3.8f, 4.6f, 0.25f, obsidian, ProceduralMesh::kMatStone),
             MatrixTranslate(0.0f, 11.4f, 0.0f), "GateLintel");
    // Wolf emblem keystone
    m.Append(ProceduralMesh::BuildSuperellipsoid(1.5f, 1.8f, 1.0f, 0.65f, 0.65f, 10, 8, {78, 72, 82, 255}, ProceduralMesh::kMatSteel),
             MatrixTranslate(0.0f, 11.8f, 2.6f), "WolfKeystone");
    // Glowing crimson rune barrier
    const MaterialSpec runeGlow{0.0f, 0.25f, 1.75f};
    m.Append(ProceduralMesh::BuildBeveledBox(8.6f, 9.6f, 0.6f, 0.08f, magma, runeGlow),
             MatrixTranslate(0.0f, 4.8f, 0.0f), "RuneBarrier");
    return m;
}

MeshData BuildLavaBridgeMesh() {
    MeshData m;
    const Color stone{78, 72, 74, 255};
    const Color rail{54, 48, 56, 255};
    m.Append(ProceduralMesh::BuildBeveledBox(14.5f, 2.2f, 52.0f, 0.35f, stone, ProceduralMesh::kMatStone),
             MatrixTranslate(0.0f, 1.1f, 0.0f), "LBridgeDeck");
    for (float sx : {-6.6f, 6.6f}) {
        m.Append(ProceduralMesh::BuildBeveledBox(1.3f, 2.0f, 52.0f, 0.16f, rail, ProceduralMesh::kMatStone),
                 MatrixTranslate(sx, 2.9f, 0.0f), "LBridgeRail");
    }
    m.Append(ProceduralMesh::BuildBeveledBox(15.2f, 18.0f, 8.0f, 0.4f, rail, ProceduralMesh::kMatStone),
             MatrixTranslate(0.0f, -8.5f, -15.0f), "LBridgePier1");
    m.Append(ProceduralMesh::BuildBeveledBox(15.2f, 18.0f, 8.0f, 0.4f, rail, ProceduralMesh::kMatStone),
             MatrixTranslate(0.0f, -8.5f,  15.0f), "LBridgePier2");
    return m;
}

MeshData BuildWarForgeFoundryMesh() {
    MeshData m;
    const Color obsidian{58, 52, 58, 255};
    const Color lava{255, 114, 26, 255};
    const Color iron{44, 42, 48, 255};
    const MaterialSpec glow{0.0f, 0.25f, 1.65f};

    m.Append(ProceduralMesh::BuildBeveledBox(20.0f, 10.0f, 14.0f, 0.35f, obsidian, ProceduralMesh::kMatStone),
             MatrixTranslate(0.0f, 5.0f, 0.0f), "FoundryBody");
    // Central tall furnace chimney + twin side stacks
    m.Append(ProceduralMesh::BuildTaperedCapsule(3.8f, 2.6f, 14.0f, 12, 3, obsidian, ProceduralMesh::kMatStone),
             MatrixTranslate(0.0f, 8.0f, -1.0f), "MainStack");
    m.Append(ProceduralMesh::BuildTaperedCapsule(2.0f, 1.5f, 10.0f, 10, 2, iron, ProceduralMesh::kMatSteel),
             MatrixTranslate(-7.5f, 7.5f, 0.0f), "SideStackL");
    m.Append(ProceduralMesh::BuildTaperedCapsule(2.0f, 1.5f, 10.0f, 10, 2, iron, ProceduralMesh::kMatSteel),
             MatrixTranslate( 7.5f, 7.5f, 0.0f), "SideStackR");
    // Molten furnace hearth & pouring lava channel
    m.Append(ProceduralMesh::BuildSuperellipsoid(4.2f, 3.0f, 1.6f, 0.6f, 0.6f, 12, 8, lava, glow),
             MatrixTranslate(0.0f, 3.4f, 6.8f), "ForgeHearth");
    m.Append(ProceduralMesh::BuildBeveledBox(3.6f, 0.8f, 14.0f, 0.12f, lava, glow),
             MatrixTranslate(0.0f, 0.5f, 12.0f), "LavaChannel");
    // Giant foundry wheel on left side
    std::vector<Vector2> wheel = {{4.2f, -0.5f}, {5.2f, -0.5f}, {5.2f, 0.5f}, {4.2f, 0.5f}};
    m.Append(ProceduralMesh::BuildLatheCatmullRom(wheel, 16, 2, iron, ProceduralMesh::kMatSteel),
             MatrixMultiply(MatrixRotateZ(kPi * 0.5f), MatrixTranslate(-10.5f, 5.2f, 2.0f)), "ForgeWheel");
    return m;
}

MeshData BuildRitualMonolithMesh() {
    MeshData m;
    const Color obsidian{38, 34, 44, 255};
    const Color rune{255, 118, 28, 255};
    const MaterialSpec glow{0.0f, 0.25f, 1.75f};
    m.Append(ProceduralMesh::BuildTaperedCapsule(2.4f, 0.9f, 16.0f, 8, 3, obsidian, ProceduralMesh::kMatStone),
             MatrixIdentity(), "MonolithBody");
    m.Append(ProceduralMesh::BuildBeveledBox(0.55f, 9.5f, 2.8f, 0.08f, rune, glow),
             MatrixTranslate(0.0f, 7.2f, 0.5f), "MonolithRune");
    return m;
}

MeshData BuildRitualLavaPitMesh() {
    MeshData m;
    const Color obsidian{50, 44, 52, 255};
    const Color lava{255, 98, 22, 255};
    const MaterialSpec glow{0.0f, 0.25f, 1.7f};
    std::vector<Vector2> rim = {{9.5f, 0.0f}, {13.8f, 0.0f}, {13.5f, 2.8f}, {10.0f, 3.0f}, {9.2f, 0.4f}};
    m.Append(ProceduralMesh::BuildLatheCatmullRom(rim, 24, 2, obsidian, ProceduralMesh::kMatStone),
             MatrixIdentity(), "PitRim");
    m.Append(ProceduralMesh::BuildLoopIcosphere(9.8f, 2, lava, glow),
             MatrixMultiply(MatrixScale(1.0f, 0.12f, 1.0f), MatrixTranslate(0.0f, 0.95f, 0.0f)), "PitLava");
    return m;
}

MeshData BuildKeepGatehouseMesh() {
    MeshData m;
    const Color obsidian{58, 52, 62, 255};
    const Color lava{255, 108, 28, 255};
    const MaterialSpec glow{0.0f, 0.3f, 1.5f};
    m.Append(ProceduralMesh::BuildBeveledBox(36.0f, 18.0f, 12.0f, 0.4f, obsidian, ProceduralMesh::kMatStone),
             MatrixTranslate(0.0f, 9.0f, 0.0f), "KeepFront");
    for (float sx : {-18.0f, -8.5f, 8.5f, 18.0f}) {
        m.Append(ProceduralMesh::BuildTaperedCapsule(4.0f, 3.6f, 26.0f, 10, 3, obsidian, ProceduralMesh::kMatStone),
                 MatrixTranslate(sx, 0.0f, 3.0f), "KeepBastion");
    }
    // Glowing inner doorway
    m.Append(ProceduralMesh::BuildBeveledBox(7.2f, 10.5f, 1.8f, 0.2f, lava, glow),
             MatrixTranslate(0.0f, 5.2f, 5.6f), "KeepPortal");
    return m;
}

MeshData BuildKeepSpireMesh() {
    MeshData m;
    const Color obsidian{46, 42, 52, 255};
    const Color fire{255, 134, 26, 255};
    const MaterialSpec glow{0.0f, 0.25f, 1.8f};
    m.Append(ProceduralMesh::BuildTaperedCapsule(9.5f, 6.2f, 44.0f, 12, 4, obsidian, ProceduralMesh::kMatStone),
             MatrixIdentity(), "SpireShaft");
    // Curved demonic crown horns atop central spire
    for (int i = 0; i < 4; ++i) {
        const float a = static_cast<float>(i) * (kPi * 0.5f) + 0.4f;
        m.Append(ProceduralMesh::BuildTaperedCapsule(2.0f, 0.3f, 12.0f, 8, 2, {34, 30, 38, 255}, ProceduralMesh::kMatSteel),
                 MatrixTranslate(std::cos(a) * 5.8f, 41.0f, std::sin(a) * 5.8f), "SpireHorn");
    }
    std::vector<Vector2> crownFire = {{0.2f, 14.0f}, {5.2f, 6.5f}, {6.8f, 1.0f}, {0.5f, 0.0f}};
    m.Append(ProceduralMesh::BuildLatheCatmullRom(crownFire, 14, 2, fire, glow),
             MatrixTranslate(0.0f, 42.5f, 0.0f), "SpireVolcano");
    return m;
}

MeshData BuildThroneChairMesh() {
    MeshData m;
    const Color obsidian{36, 32, 42, 255};
    const Color ember{255, 96, 22, 255};
    const MaterialSpec glow{0.0f, 0.25f, 1.6f};
    m.Append(ProceduralMesh::BuildBeveledBox(6.8f, 1.8f, 5.2f, 0.2f, obsidian, ProceduralMesh::kMatStone),
             MatrixTranslate(0.0f, 0.9f, 0.0f), "ThroneDais");
    m.Append(ProceduralMesh::BuildBeveledBox(3.8f, 1.6f, 2.8f, 0.16f, obsidian, ProceduralMesh::kMatStone),
             MatrixTranslate(0.0f, 2.4f, 0.0f), "ThroneSeat");
    m.Append(ProceduralMesh::BuildBeveledBox(4.2f, 6.8f, 1.2f, 0.2f, obsidian, ProceduralMesh::kMatStone),
             MatrixTranslate(0.0f, 5.6f, -1.2f), "ThroneBack");
    for (float sx : {-2.2f, 2.2f}) {
        m.Append(ProceduralMesh::BuildTaperedCapsule(0.75f, 0.12f, 4.2f, 8, 2, obsidian, ProceduralMesh::kMatSteel),
                 MatrixTranslate(sx, 8.2f, -1.2f), "ThroneHorn");
    }
    m.Append(ProceduralMesh::BuildBeveledBox(0.5f, 4.0f, 1.3f, 0.06f, ember, glow),
             MatrixTranslate(0.0f, 5.4f, -1.1f), "ThroneRune");
    return m;
}

MeshData BuildCragPeakMesh() {
    MeshData m;
    const Color basalt{44, 38, 44, 255};
    const Color lava{255, 96, 20, 255};
    const MaterialSpec glow{0.0f, 0.3f, 1.45f};
    m.Append(ProceduralMesh::BuildTaperedCapsule(26.0f, 3.2f, 68.0f, 10, 4, basalt, ProceduralMesh::kMatStone),
             MatrixIdentity(), "PeakBody");
    m.Append(ProceduralMesh::BuildBeveledBox(1.8f, 38.0f, 18.0f, 0.4f, lava, glow),
             MatrixMultiply(MatrixRotateZ(0.22f), MatrixTranslate(4.5f, 22.0f, 4.0f)), "PeakCrack");
    return m;
}

MeshData BuildLavaWaterfallMesh() {
    MeshData m;
    const Color lava{255, 118, 28, 255};
    const MaterialSpec glow{0.0f, 0.2f, 1.75f};
    m.Append(ProceduralMesh::BuildBeveledBox(6.8f, 28.0f, 1.6f, 0.3f, lava, glow),
             MatrixTranslate(0.0f, -14.0f, 0.0f), "LavaFall");
    return m;
}

MeshData BuildStoneStairsMesh() {
    MeshData m;
    const Color stone{78, 72, 74, 255};
    for (int i = 0; i < 8; ++i) {
        const float y = static_cast<float>(i) * 0.72f + 0.36f;
        const float z = static_cast<float>(i) * 1.4f - 4.9f;
        m.Append(ProceduralMesh::BuildBeveledBox(14.0f, 0.75f, 1.6f, 0.1f, stone, ProceduralMesh::kMatStone),
                 MatrixTranslate(0.0f, y, z), "Step");
    }
    return m;
}

MeshData BuildWolfBannerMesh() {
    MeshData m;
    const Color pole{54, 48, 56, 255};
    const Color cloth{164, 34, 38, 255};
    m.Append(ProceduralMesh::BuildTaperedCapsule(0.18f, 0.12f, 7.6f, 8, 2, pole, ProceduralMesh::kMatSteel),
             MatrixIdentity(), "WPole");
    Vector3 ctrl[4][4];
    for (int r = 0; r < 4; ++r) {
        for (int c = 0; c < 4; ++c) {
            const float u = static_cast<float>(r) / 3.0f;
            const float v = static_cast<float>(c) / 3.0f;
            ctrl[r][c] = {v * 2.8f - 1.4f, 6.8f - u * 4.4f, std::sin(v * kPi) * 0.25f};
        }
    }
    m.Append(ProceduralMesh::BuildCubicBezierPatch(ctrl, 6, 6, 0.08f, cloth, ProceduralMesh::kMatCloth),
             MatrixIdentity(), "WCloth");
    return m;
}

void AddProp(EnemyCamp& c, const WorldGen& world, BuildingKind kind,
             float x, float z, float yaw, float scale, Color tint = WHITE,
             float halfCollider = 0.0f, float colliderH = 6.0f, float yOffset = 0.0f) {
    const float y = world.SampleHeight(x, z) + yOffset;
    c.props.push_back({{x, y, z}, yaw, scale, kind, tint});
    if (halfCollider > 0.05f) {
        const float r = halfCollider * scale;
        c.colliders.push_back({{x - r, y, z - r}, {x + r, y + colliderH * scale, z + r}});
    }
}

void AddPropAbs(EnemyCamp& c, BuildingKind kind,
                float x, float y, float z, float yaw, float scale, Color tint = WHITE,
                float halfCollider = 0.0f, float colliderH = 8.0f) {
    c.props.push_back({{x, y, z}, yaw, scale, kind, tint});
    if (halfCollider > 0.05f) {
        const float r = halfCollider * scale;
        c.colliders.push_back({{x - r, y, z - r}, {x + r, y + colliderH * scale, z + r}});
    }
}

} // namespace

void CampBuilder::PopulateOuterCamp(EnemyCamp& c, const WorldGen& world, Rng& rng) {
    c.zone = CampZone::OuterScout;
    c.radius = 18.0f;
    AddProp(c, world, BuildingKind::Campfire, c.center.x, c.center.z, 0.0f, 1.0f);
    AddProp(c, world, BuildingKind::WarTent, c.center.x - 6.5f, c.center.z - 4.0f, 0.6f, 0.9f, WHITE, 2.5f, 3.8f);
    AddProp(c, world, BuildingKind::SpikedBarricade, c.center.x + 6.5f, c.center.z + 5.0f, -0.7f, 0.9f);
    c.chestPos = {c.center.x - 3.5f, world.SampleHeight(c.center.x - 3.5f, c.center.z - 2.0f), c.center.z - 2.0f};
    AddProp(c, world, BuildingKind::LootChest, c.chestPos.x, c.chestPos.z, 0.4f, 0.85f);

    const int count = rng.RangeInt(2, 3);
    for (int i = 0; i < count; ++i) {
        const float ang = static_cast<float>(i) * (kTwoPi / static_cast<float>(count));
        const int tier = (i == count - 1 && rng.Chance(0.45f)) ? 1 : 0; // Scout or Marksman
        c.spawns.push_back({tier,
                            {c.center.x + std::cos(ang) * 7.5f, world.SampleHeight(c.center.x + std::cos(ang) * 7.5f, c.center.z + std::sin(ang) * 7.5f), c.center.z + std::sin(ang) * 7.5f},
                            -ang, c.id});
    }
}

void CampBuilder::PopulateMidCamp(EnemyCamp& c, const WorldGen& world, Rng& rng) {
    c.zone = CampZone::MidPalisade;
    c.radius = 28.0f;
    AddProp(c, world, BuildingKind::Campfire, c.center.x, c.center.z, 0.0f, 1.1f);
    AddProp(c, world, BuildingKind::WarTent, c.center.x - 8.5f, c.center.z - 7.5f, 0.5f, 1.0f, WHITE, 2.8f, 4.0f);
    AddProp(c, world, BuildingKind::WarTent, c.center.x + 8.5f, c.center.z - 6.5f, -0.5f, 1.0f, WHITE, 2.8f, 4.0f);
    AddProp(c, world, BuildingKind::Watchtower, c.center.x + 15.0f, c.center.z - 14.0f, 0.0f, 0.95f, WHITE, 2.2f, 11.0f);
    AddProp(c, world, BuildingKind::Brazier, c.center.x - 4.0f, c.center.z + 12.0f, 0.0f, 1.0f);
    AddProp(c, world, BuildingKind::Brazier, c.center.x + 4.0f, c.center.z + 12.0f, 0.0f, 1.0f);
    c.chestPos = {c.center.x, world.SampleHeight(c.center.x, c.center.z - 11.0f), c.center.z - 11.0f};
    AddProp(c, world, BuildingKind::LootChest, c.chestPos.x, c.chestPos.z, 0.0f, 1.0f);

    // Timber palisade arc leaving front gap
    for (int i = 0; i < 8; ++i) {
        if (i == 2) continue;
        const float ang = static_cast<float>(i) * (kTwoPi / 8.0f);
        AddProp(c, world, BuildingKind::PalisadeWall,
                c.center.x + std::cos(ang) * 20.5f, c.center.z + std::sin(ang) * 20.5f,
                -ang + kPi * 0.5f, 1.0f, WHITE, 1.5f, 4.2f);
    }

    const int count = rng.RangeInt(5, 7);
    for (int i = 0; i < count; ++i) {
        const float ang = static_cast<float>(i) * (kTwoPi / static_cast<float>(count));
        int tier = 0;
        if (i == 0) tier = 2;      // Ironhide Shield-Brute
        else if (i == 1 || i == 2) tier = 1; // Cinderbow Marksman
        else if (i == 3 && rng.Chance(0.5f)) tier = 3; // Hex-Pyre Cultist
        const float sx = c.center.x + std::cos(ang) * 11.5f;
        const float sz = c.center.z + std::sin(ang) * 11.5f;
        c.spawns.push_back({tier, {sx, world.SampleHeight(sx, sz), sz}, -ang, c.id});
    }
}

void CampBuilder::PopulatePerimeterCamp(EnemyCamp& c, const WorldGen& world, Rng& rng) {
    c.zone = CampZone::PerimeterWarCamp;
    c.radius = 36.0f;
    AddProp(c, world, BuildingKind::Campfire, c.center.x, c.center.z, 0.0f, 1.25f);
    AddProp(c, world, BuildingKind::Watchtower, c.center.x - 19.0f, c.center.z - 17.0f, 0.5f, 1.05f, WHITE, 2.4f, 11.0f);
    AddProp(c, world, BuildingKind::Watchtower, c.center.x + 19.0f, c.center.z - 17.0f, -0.5f, 1.05f, WHITE, 2.4f, 11.0f);
    AddProp(c, world, BuildingKind::WarTent, c.center.x - 12.0f, c.center.z + 6.0f, 1.1f, 1.1f, WHITE, 3.0f, 4.2f);
    AddProp(c, world, BuildingKind::WarTent, c.center.x + 12.0f, c.center.z + 6.0f, -1.1f, 1.1f, WHITE, 3.0f, 4.2f);
    AddProp(c, world, BuildingKind::Banner, c.center.x - 6.0f, c.center.z + 18.0f, 0.0f, 1.15f);
    AddProp(c, world, BuildingKind::Banner, c.center.x + 6.0f, c.center.z + 18.0f, 0.0f, 1.15f);
    c.chestPos = {c.center.x, world.SampleHeight(c.center.x, c.center.z - 15.0f), c.center.z - 15.0f};
    AddProp(c, world, BuildingKind::LootChest, c.chestPos.x, c.chestPos.z, 0.0f, 1.15f);

    for (int i = 0; i < 10; ++i) {
        if (i == 2 || i == 3) continue;
        const float ang = static_cast<float>(i) * (kTwoPi / 10.0f);
        AddProp(c, world, (i % 2 == 0) ? BuildingKind::PalisadeWall : BuildingKind::SpikedBarricade,
                c.center.x + std::cos(ang) * 26.0f, c.center.z + std::sin(ang) * 26.0f,
                -ang + kPi * 0.5f, 1.1f, WHITE, 1.8f, 4.2f);
    }

    const int count = rng.RangeInt(9, 12);
    for (int i = 0; i < count; ++i) {
        const float ang = static_cast<float>(i) * (kTwoPi / static_cast<float>(count));
        int tier = 0;
        if (i == 0) tier = 4;      // Dread-Boar Outrider!
        else if (i == 1) tier = 3; // Hex-Pyre Cultist
        else if (i == 2 || i == 3) tier = 2; // Ironhide Shield-Brute
        else if (i <= 6) tier = 1; // Cinderbow Marksman
        else tier = 0;             // Raider Scout
        const float sx = c.center.x + std::cos(ang) * 14.5f;
        const float sz = c.center.z + std::sin(ang) * 14.5f;
        c.spawns.push_back({tier, {sx, world.SampleHeight(sx, sz), sz}, -ang, c.id});
    }
}

void CampBuilder::BuildFullAshfangStronghold(EnemyCamp& c, const WorldGen& world) {
    (void)world;
    c.zone = CampZone::AshfangStronghold;
    c.name = "Ashfang Stronghold";
    c.center = {STRONGHOLD_WORLD_X, 18.0f, STRONGHOLD_WORLD_Z};
    c.radius = 155.0f;
    c.distToStronghold = 0.0f;

    // Oriented SW -> NE: forward vector points toward NE (+0.707, -0.707)
    const float yawBase = -kPi * 0.25f;
    const float baseY = 18.0f;
    const Vector3 fwd{0.7071f, 0.0f, -0.7071f};
    const Vector3 right{0.7071f, 0.0f, 0.7071f};
    auto toWorld = [&](float localRight, float localFwd) -> Vector2 {
        return {
            c.center.x + right.x * localRight + fwd.x * localFwd,
            c.center.z + right.z * localRight + fwd.z * localFwd
        };
    };

    // --- Zone A: Outer Approach & Rune-Sealed Obsidian Gate ---
    const Vector2 gateW = toWorld(0.0f, -92.0f);
    strongholdGatePos_ = {gateW.x, baseY, gateW.y};
    AddPropAbs(c, BuildingKind::SealedRuneGate, gateW.x, baseY, gateW.y, yawBase, 1.1f);
    for (float s : {-17.0f, 17.0f}) {
        const Vector2 t = toWorld(s, -92.0f);
        AddPropAbs(c, BuildingKind::ObsidianTower, t.x, baseY, t.y, yawBase, 1.0f, WHITE, 4.5f, 16.0f);
    }
    for (float s : {-11.0f, 11.0f}) {
        const Vector2 b = toWorld(s, -96.0f);
        AddPropAbs(c, BuildingKind::Banner, b.x, baseY + 3.0f, b.y, yawBase, 1.25f);
        const Vector2 br = toWorld(s * 0.6f, -104.0f);
        AddPropAbs(c, BuildingKind::Brazier, br.x, baseY, br.y, yawBase, 1.15f);
    }
    // Outer curtain walls flanking the gate
    for (float s : {-33.0f, -49.0f, 33.0f, 49.0f}) {
        const Vector2 w = toWorld(s, -92.0f);
        AddPropAbs(c, BuildingKind::ObsidianWall, w.x, baseY, w.y, yawBase, 1.0f, WHITE, 3.0f, 10.5f);
    }
    // Outside war tents & spiked barricades
    const Vector2 tentL = toWorld(-38.0f, -108.0f);
    const Vector2 tentR = toWorld( 36.0f, -110.0f);
    AddPropAbs(c, BuildingKind::WarTent, tentL.x, baseY, tentL.y, yawBase + 0.4f, 1.35f, WHITE, 3.4f, 4.8f);
    AddPropAbs(c, BuildingKind::WarTent, tentR.x, baseY, tentR.y, yawBase - 0.5f, 1.35f, WHITE, 3.4f, 4.8f);
    for (float s : {-22.0f, 22.0f}) {
        const Vector2 sp = toWorld(s, -114.0f);
        AddPropAbs(c, BuildingKind::SpikedBarricade, sp.x, baseY, sp.y, yawBase, 1.2f);
    }

    // --- Zone B: Outer War-Yard (inside outer gate) ---
    for (float s : {-28.0f, 28.0f}) {
        const Vector2 wt = toWorld(s, -62.0f);
        AddPropAbs(c, BuildingKind::Watchtower, wt.x, baseY, wt.y, yawBase, 1.05f, WHITE, 2.5f, 11.0f);
    }
    for (float s : {-8.0f, -3.5f, 1.0f}) {
        const Vector2 dm = toWorld(s + 14.0f, -72.0f);
        AddPropAbs(c, BuildingKind::TrainingDummy, dm.x, baseY, dm.y, yawBase, 1.15f);
    }
    const Vector2 yardTent1 = toWorld(-22.0f, -48.0f);
    const Vector2 yardTent2 = toWorld( 22.0f, -74.0f);
    AddPropAbs(c, BuildingKind::WarTent, yardTent1.x, baseY, yardTent1.y, yawBase + 0.8f, 1.15f);
    AddPropAbs(c, BuildingKind::WarTent, yardTent2.x, baseY, yardTent2.y, yawBase - 0.8f, 1.15f);

    // --- Zone C: Grand Lava-Chasm Stone Bridge ---
    const Vector2 brPos = toWorld(0.0f, -24.0f);
    AddPropAbs(c, BuildingKind::LavaBridge, brPos.x, baseY + 0.5f, brPos.y, yawBase, 1.0f);
    for (float lf : {-44.0f, -24.0f, -4.0f}) {
        const Vector2 bL = toWorld(-6.8f, lf);
        const Vector2 bR = toWorld( 6.8f, lf);
        AddPropAbs(c, BuildingKind::Brazier, bL.x, baseY + 2.8f, bL.y, yawBase, 1.0f);
        AddPropAbs(c, BuildingKind::Brazier, bR.x, baseY + 2.8f, bR.y, yawBase, 1.0f);
    }
    // Lava waterfalls framing the chasm beneath the bridge
    const Vector2 wfL = toWorld(-26.0f, -18.0f);
    const Vector2 wfR = toWorld( 26.0f, -18.0f);
    AddPropAbs(c, BuildingKind::LavaWaterfall, wfL.x, baseY + 4.0f, wfL.y, yawBase, 1.0f);
    AddPropAbs(c, BuildingKind::LavaWaterfall, wfR.x, baseY + 4.0f, wfR.y, yawBase, 1.0f);

    // --- Zone D: East Volcanic Crag Wing (War-Forge Foundry & Obsidian Ritual Pit) ---
    const Vector2 forgeW = toWorld(48.0f, -16.0f);
    strongholdForgePos_ = {forgeW.x, baseY + 2.0f, forgeW.y};
    AddPropAbs(c, BuildingKind::WarForgeFoundry, forgeW.x, baseY + 2.0f, forgeW.y, yawBase - kPi * 0.5f, 1.0f, WHITE, 8.0f, 12.0f);
    const Vector2 ritualW = toWorld(76.0f, -14.0f);
    strongholdRitualPos_ = {ritualW.x, baseY + 3.0f, ritualW.y};
    AddPropAbs(c, BuildingKind::RitualLavaPit, ritualW.x, baseY + 2.8f, ritualW.y, yawBase, 1.0f);
    for (int i = 0; i < 4; ++i) {
        const float a = static_cast<float>(i) * (kPi * 0.5f) + 0.4f;
        AddPropAbs(c, BuildingKind::RitualMonolith,
                   ritualW.x + std::cos(a) * 14.5f, baseY + 2.8f, ritualW.y + std::sin(a) * 14.5f,
                   -a, 0.95f, WHITE, 1.8f, 14.0f);
    }
    const Vector2 rStair = toWorld(58.0f, -38.0f);
    AddPropAbs(c, BuildingKind::StoneStairs, rStair.x, baseY - 0.5f, rStair.y, yawBase, 0.8f);

    // --- Zone E: Upper Citadel Middle Courtyard & Grand Staircase ---
    for (float s : {-36.0f, -20.0f, 20.0f, 36.0f}) {
        const Vector2 cw = toWorld(s, 8.0f);
        AddPropAbs(c, BuildingKind::ObsidianWall, cw.x, baseY + 4.0f, cw.y, yawBase, 1.0f, WHITE, 3.0f, 10.0f);
    }
    for (float s : {-42.0f, 42.0f}) {
        const Vector2 ct = toWorld(s, 8.0f);
        AddPropAbs(c, BuildingKind::ObsidianTower, ct.x, baseY + 4.0f, ct.y, yawBase, 1.05f, WHITE, 4.5f, 16.0f);
    }
    const Vector2 stairsPos = toWorld(0.0f, 20.0f);
    AddPropAbs(c, BuildingKind::StoneStairs, stairsPos.x, baseY + 3.0f, stairsPos.y, yawBase, 1.15f);

    // --- Zone F: Inner Keep, Horned Volcanic Spire & Circular Throne Arena ---
    const Vector2 keepGate = toWorld(0.0f, 34.0f);
    AddPropAbs(c, BuildingKind::KeepGatehouse, keepGate.x, baseY + 8.0f, keepGate.y, yawBase, 1.1f);
    const Vector2 arenaW = toWorld(0.0f, 56.0f);
    strongholdArenaPos_ = {arenaW.x, baseY + 8.5f, arenaW.y};
    AddPropAbs(c, BuildingKind::KeepSpire, toWorld(0.0f, 76.0f).x, baseY + 8.0f, toWorld(0.0f, 76.0f).y, yawBase, 1.15f);
    AddPropAbs(c, BuildingKind::ThroneChair, toWorld(0.0f, 64.0f).x, baseY + 8.5f, toWorld(0.0f, 64.0f).y, yawBase, 1.25f);
    for (float s : {-24.0f, 24.0f}) {
        const Vector2 kt = toWorld(s, 58.0f);
        AddPropAbs(c, BuildingKind::ObsidianTower, kt.x, baseY + 8.0f, kt.y, yawBase, 1.2f, WHITE, 4.5f, 16.0f);
    }
    c.chestPos = {toWorld(10.0f, 60.0f).x, baseY + 8.5f, toWorld(10.0f, 60.0f).y};
    AddPropAbs(c, BuildingKind::LootChest, c.chestPos.x, c.chestPos.y, c.chestPos.z, yawBase, 1.35f);

    // Dramatic volcanic crag peaks framing the Stronghold skyline
    const Vector2 peakL = toWorld(-88.0f, 44.0f);
    const Vector2 peakR = toWorld( 96.0f, 22.0f);
    const Vector2 peakB = toWorld(-42.0f, 118.0f);
    AddPropAbs(c, BuildingKind::CragPeak, peakL.x, baseY - 12.0f, peakL.y, 0.3f, 1.3f);
    AddPropAbs(c, BuildingKind::CragPeak, peakR.x, baseY - 14.0f, peakR.y, -0.5f, 1.25f);
    AddPropAbs(c, BuildingKind::CragPeak, peakB.x, baseY - 10.0f, peakB.y, 1.1f, 1.45f);

    // Stronghold Garrison Spawns (outer gate + war-yard + forge/ritual + Warlord Malakor inside Keep)
    auto spawn = [&](int tier, float lr, float lf, float y) {
        const Vector2 p = toWorld(lr, lf);
        c.spawns.push_back({tier, {p.x, y, p.y}, yawBase + kPi, c.id});
    };
    spawn(2, -7.0f, -102.0f, baseY); // Ironhide Shield-Brute gate guard
    spawn(2,  7.0f, -102.0f, baseY); // Ironhide Shield-Brute gate guard
    spawn(1, -14.0f, -70.0f, baseY); // Marksman in war-yard
    spawn(1,  14.0f, -70.0f, baseY); // Marksman in war-yard
    spawn(4,  0.0f,  -56.0f, baseY); // Dread-Boar Outrider patrolling war-yard
    spawn(3, 52.0f,  -28.0f, baseY + 2.0f); // Hex-Pyre Cultist at War-Forge
    spawn(3, 72.0f,   -4.0f, baseY + 2.8f); // Hex-Pyre Cultist at Ritual Pit
    spawn(4,  0.0f,   -8.0f, baseY + 4.0f); // Dread-Boar Outrider on upper approach
    // Tier 6 Boss: Warlord Malakor inside the Inner Keep Throne Arena!
    spawn(5,  0.0f,   56.0f, baseY + 8.5f);
}

void CampBuilder::BuildLayout(WorldGen& world, const SettlementBuilder& settlements) {
    camps_.clear();
    Rng rng(world.Seed() ^ 0xA54F4A62026ULL);

    // Sparse Poisson-disc sampling across the 4 km map
    std::vector<Vector2> accepted;
    constexpr int targetCamps = 15;
    constexpr float minCampSpacing = 340.0f;

    int nextId = 0;
    for (int attempt = 0; attempt < 900 && static_cast<int>(accepted.size()) < targetCamps; ++attempt) {
        const float x = rng.Range(-1580.0f, 1580.0f);
        const float z = rng.Range(-1580.0f, 1580.0f);

        // Reject Oakhaven safe zone & Stronghold core
        if (Dist2D(x, z, OAKHAVEN_WORLD_X, OAKHAVEN_WORLD_Z) < 220.0f) continue;
        const float distS = Dist2D(x, z, STRONGHOLD_WORLD_X, STRONGHOLD_WORLD_Z);
        if (distS < 310.0f) continue;

        // Reject river & roads
        if (world.SampleRiverDistance(x, z) < 72.0f) continue;
        if (world.SampleRoadWeight(x, z) > 0.05f) continue;

        // Reject villages
        bool nearVillage = false;
        for (const auto& s : settlements.Settlements()) {
            if (Dist2D(x, z, s.center.x, s.center.z) < s.radius + 95.0f) {
                nearVillage = true;
                break;
            }
        }
        if (nearVillage) continue;

        // Enforce Poisson-disc spacing
        bool tooClose = false;
        for (const auto& a : accepted) {
            if (Dist2D(x, z, a.x, a.y) < minCampSpacing) {
                tooClose = true;
                break;
            }
        }
        if (tooClose) continue;

        accepted.push_back({x, z});
        const float targetH = world.SampleHeight(x, z);
        const float padR = (distS <= 950.0f) ? 34.0f : ((distS <= 1900.0f) ? 26.0f : 19.0f);
        world.RegisterPlateau({x, z}, padR, padR + 28.0f, targetH);

        EnemyCamp c;
        c.id = nextId++;
        c.center = {x, targetH, z};
        c.distToStronghold = distS;

        if (distS > 1900.0f) {
            c.name = "Ashfang Scout Camp";
            PopulateOuterCamp(c, world, rng);
        } else if (distS > 950.0f) {
            c.name = "Ashfang Palisade Outpost";
            PopulateMidCamp(c, world, rng);
        } else {
            c.name = "Ashfang War-Camp";
            PopulatePerimeterCamp(c, world, rng);
        }
        camps_.push_back(std::move(c));
    }

    // Add the grand multi-courtyard Ashfang Stronghold
    EnemyCamp sh;
    sh.id = nextId++;
    strongholdCampId_ = sh.id;
    BuildFullAshfangStronghold(sh, world);
    camps_.push_back(std::move(sh));
}

void CampBuilder::InitGpuResources() {
    if (gpuReady_) return;
    warTentMesh_        = BuildWarTentMesh().UploadToRaylibMesh();
    palisadeMesh_       = BuildPalisadeWallMesh().UploadToRaylibMesh();
    barricadeMesh_      = BuildSpikedBarricadeMesh().UploadToRaylibMesh();
    trainingDummyMesh_  = BuildTrainingDummyMesh().UploadToRaylibMesh();
    brazierMesh_        = BuildBrazierMesh().UploadToRaylibMesh();
    lootChestMesh_      = BuildLootChestMesh().UploadToRaylibMesh();
    watchtowerMesh_     = BuildCampWatchtowerMesh().UploadToRaylibMesh();
    campfireMesh_       = BuildBrazierMesh().UploadToRaylibMesh();

    obsidianWallMesh_   = BuildObsidianWallMesh().UploadToRaylibMesh();
    obsidianTowerMesh_  = BuildObsidianTowerMesh().UploadToRaylibMesh();
    sealedRuneGateMesh_ = BuildSealedRuneGateMesh().UploadToRaylibMesh();
    lavaBridgeMesh_     = BuildLavaBridgeMesh().UploadToRaylibMesh();
    warForgeMesh_       = BuildWarForgeFoundryMesh().UploadToRaylibMesh();
    ritualMonolithMesh_ = BuildRitualMonolithMesh().UploadToRaylibMesh();
    ritualLavaPitMesh_  = BuildRitualLavaPitMesh().UploadToRaylibMesh();
    keepGatehouseMesh_  = BuildKeepGatehouseMesh().UploadToRaylibMesh();
    keepSpireMesh_      = BuildKeepSpireMesh().UploadToRaylibMesh();
    throneChairMesh_    = BuildThroneChairMesh().UploadToRaylibMesh();
    cragPeakMesh_       = BuildCragPeakMesh().UploadToRaylibMesh();
    lavaWaterfallMesh_  = BuildLavaWaterfallMesh().UploadToRaylibMesh();
    stoneStairsMesh_    = BuildStoneStairsMesh().UploadToRaylibMesh();
    wolfBannerMesh_     = BuildWolfBannerMesh().UploadToRaylibMesh();
    gpuReady_ = true;
}

void CampBuilder::Shutdown() {
    if (!gpuReady_) return;
    auto unload = [](Mesh& m) { if (m.vertexCount > 0) UnloadMesh(m); m = {}; };
    unload(warTentMesh_);
    unload(palisadeMesh_);
    unload(barricadeMesh_);
    unload(trainingDummyMesh_);
    unload(brazierMesh_);
    unload(lootChestMesh_);
    unload(watchtowerMesh_);
    unload(campfireMesh_);
    unload(obsidianWallMesh_);
    unload(obsidianTowerMesh_);
    unload(sealedRuneGateMesh_);
    unload(lavaBridgeMesh_);
    unload(warForgeMesh_);
    unload(ritualMonolithMesh_);
    unload(ritualLavaPitMesh_);
    unload(keepGatehouseMesh_);
    unload(keepSpireMesh_);
    unload(throneChairMesh_);
    unload(cragPeakMesh_);
    unload(lavaWaterfallMesh_);
    unload(stoneStairsMesh_);
    unload(wolfBannerMesh_);
    gpuReady_ = false;
}

int CampBuilder::ClearedCount() const {
    int n = 0;
    for (const auto& c : camps_) if (c.cleared) ++n;
    return n;
}

void CampBuilder::GatherNearbyColliders(Vector3 playerPos, float maxDist, std::vector<ColliderAABB>& outBoxes) const {
    for (const auto& c : camps_) {
        if (Dist2D(playerPos.x, playerPos.z, c.center.x, c.center.z) > maxDist + c.radius) continue;
        for (const auto& b : c.colliders) outBoxes.push_back(b);
    }
}

void CampBuilder::Render(RenderPass pass, ShaderPipeline& pipeline, Vector3 focusPos, float globalTime,
                         const Texture2D* strongholdTex) const {
    if (!gpuReady_) return;
    (void)globalTime;
    for (const auto& c : camps_) {
        const float maxD = (c.zone == CampZone::AshfangStronghold) ? 2600.0f : (BUILDING_DRAW_DIST + c.radius);
        if (Dist2D(focusPos.x, focusPos.z, c.center.x, c.center.z) > maxD) continue;
        for (const auto& b : c.props) {
            if (b.kind == BuildingKind::SealedRuneGate && strongholdGateOpen_) continue;
            const Mesh* mesh = nullptr;
            switch (b.kind) {
                case BuildingKind::WarTent:         mesh = &warTentMesh_; break;
                case BuildingKind::PalisadeWall:    mesh = &palisadeMesh_; break;
                case BuildingKind::SpikedBarricade: mesh = &barricadeMesh_; break;
                case BuildingKind::TrainingDummy:   mesh = &trainingDummyMesh_; break;
                case BuildingKind::Brazier:         mesh = &brazierMesh_; break;
                case BuildingKind::Campfire:        mesh = &campfireMesh_; break;
                case BuildingKind::LootChest:       mesh = &lootChestMesh_; break;
                case BuildingKind::Watchtower:      mesh = &watchtowerMesh_; break;
                case BuildingKind::Banner:          mesh = &wolfBannerMesh_; break;
                case BuildingKind::ObsidianWall:    mesh = &obsidianWallMesh_; break;
                case BuildingKind::ObsidianTower:   mesh = &obsidianTowerMesh_; break;
                case BuildingKind::SealedRuneGate:  mesh = &sealedRuneGateMesh_; break;
                case BuildingKind::LavaBridge:      mesh = &lavaBridgeMesh_; break;
                case BuildingKind::WarForgeFoundry: mesh = &warForgeMesh_; break;
                case BuildingKind::RitualMonolith:  mesh = &ritualMonolithMesh_; break;
                case BuildingKind::RitualLavaPit:   mesh = &ritualLavaPitMesh_; break;
                case BuildingKind::KeepGatehouse:   mesh = &keepGatehouseMesh_; break;
                case BuildingKind::KeepSpire:       mesh = &keepSpireMesh_; break;
                case BuildingKind::ThroneChair:     mesh = &throneChairMesh_; break;
                case BuildingKind::CragPeak:        mesh = &cragPeakMesh_; break;
                case BuildingKind::LavaWaterfall:   mesh = &lavaWaterfallMesh_; break;
                case BuildingKind::StoneStairs:     mesh = &stoneStairsMesh_; break;
                default: break;
            }
            if (!mesh || mesh->vertexCount == 0) continue;
            const Texture2D* texOv = nullptr;
            if (b.kind == BuildingKind::ObsidianWall || b.kind == BuildingKind::ObsidianTower ||
                b.kind == BuildingKind::KeepGatehouse || b.kind == BuildingKind::KeepSpire ||
                b.kind == BuildingKind::ThroneChair || b.kind == BuildingKind::LavaBridge ||
                b.kind == BuildingKind::RitualMonolith || b.kind == BuildingKind::WarForgeFoundry ||
                b.kind == BuildingKind::CragPeak) {
                texOv = strongholdTex;
            }
            pipeline.DrawMeshPart(pass, *mesh,
                                  MatrixFromPosYawScale(b.pos, b.yaw, {b.scale, b.scale, b.scale}),
                                  b.tint, nullptr, texOv);
        }
    }
}

} // namespace ec
