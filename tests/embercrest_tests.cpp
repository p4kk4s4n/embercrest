#include <cmath>
#include <iostream>
#include <set>
#include <vector>

#include "combat/CombatSystem.hpp"
#include "combat/SkillTree.hpp"
#include "combat/WeaponCatalog.hpp"
#include "coop/PartySession.hpp"
#include "core/AutoUpdater.hpp"
#include "core/Config.hpp"
#include "core/MathUtils.hpp"
#include "entities/EnemyAI.hpp"
#include "entities/NPCQuestGiver.hpp"
#include "entities/PlayerClass.hpp"
#include "render/CameraRig.hpp"
#include "render/ChibiRig.hpp"
#include "render/ProceduralMesh.hpp"
#include "render/RibbonTrail.hpp"
#include "render/ShaderPipeline.hpp"
#include "story/VengeanceStoryManager.hpp"
#include "ui/TouchController.hpp"
#include "world/CampBuilder.hpp"
#include "world/SettlementBuilder.hpp"
#include "world/WorldGen.hpp"

namespace {

int g_failed = 0;

void Check(bool cond, const char* label) {
    if (cond) std::cout << "[PASS] " << label << "\n";
    else { std::cerr << "[FAIL] " << label << "\n"; ++g_failed; }
}

void TestWeaponCatalogAndHermiteRibbon() {
    const auto& weapons = ec::GetAllWeapons();
    Check(weapons.size() == 9, "WeaponCatalog defines all 9 procedural 3D weapons");
    Check(ec::GetWeaponDef(ec::WeaponId::PolearmHalberd).reach > ec::GetWeaponDef(ec::WeaponId::TwinCurvedSabers).reach,
          "Polearm Halberd has longer reach capsule than Twin Curved Sabers");
    Check(ec::GetWeaponDef(ec::WeaponId::RunedWarHammer).postureDamage > ec::GetWeaponDef(ec::WeaponId::BroadswordAndShield).postureDamage,
          "Runed War-Hammer inflicts higher posture damage than Broadsword");

    ec::RibbonTrail trail(12);
    trail.Emit({0.0f, 1.0f, 0.0f}, {0.0f, 0.2f, 0.0f}, WHITE, BLUE, 0.3f);
    trail.Emit({0.6f, 1.2f, 0.3f}, {0.3f, 0.3f, 0.1f}, WHITE, BLUE, 0.3f);
    trail.Emit({1.1f, 0.9f, 0.8f}, {0.5f, 0.2f, 0.3f}, WHITE, BLUE, 0.3f);
    std::vector<ec::HermiteStripVertex> strip;
    trail.GenerateHermiteStrip(strip, 4);
    Check(strip.size() == 9, "Hermite RibbonTrail subdivides 3 samples (2 spans x 4 + 1 = 9 verts)");
}

void TestTimedParryBlockCrimsonAndRiposte() {
    auto flat = [](float, float) { return 0.0f; };
    ec::PartySession party;
    party.InitSolo(0, 0.0f, 0.0f, 0.0f, ec::kPi);
    ec::CombatSystem combat;
    combat.InitForParty(party);
    combat.SpawnRaiders({0.0f, 0.0f, -2.5f}, flat);

    std::array<ec::ChibiRigState, 4> rigs{};
    ec::CombatInput tapParry{};
    tapParry.parryTapPressed = true;
    tapParry.blockHeld = true;
    combat.Step(party, tapParry, rigs, flat, 0.0f, ec::FIXED_DT);

    // Amber parriable hit inside 0.18s window -> 0 damage, 0.25x slow-mo, 40ms hitstop, Riposte ready!
    const float hpBefore = party.Slots()[0].hp;
    ec::TrainingRaider& r = combat.Raiders()[0];
    const float posBefore = r.posture;
    combat.ResolveIncomingHitOnHero(party, 0, &r, 24.0f, false, false);
    Check(std::fabs(party.Slots()[0].hp - hpBefore) < 0.01f &&
          combat.SlowMoTimer() > 0.0f &&
          combat.HitstopTimer() >= ec::IMPACT_HITSTOP_SEC - 0.001f &&
          combat.HeroStates()[0].riposteReadyTimer > 0.0f &&
          r.posture < posBefore,
          "0.18s Timed Parry negates Amber hit, triggers slow-mo/hitstop, shatters posture & opens Riposte");

    // Crimson Unblockable Slam bypasses sustained block
    combat.HeroStates()[0].parryWindowTimer = 0.0f;
    combat.HeroStates()[0].blocking = true;
    combat.ResolveIncomingHitOnHero(party, 0, &r, 30.0f, true, false);
    Check(party.Slots()[0].hp < hpBefore - 20.0f,
          "Crimson Unblockable Slam bypasses active Block");

    // Dodge-Roll i-frames evade Crimson Unblockable Slam
    const float hpBeforeDodge = party.Slots()[0].hp;
    party.SlotsMutable()[0].dodgeTimer = ec::DODGE_ROLL_DURATION;
    combat.ResolveIncomingHitOnHero(party, 0, &r, 30.0f, true, false);
    Check(std::fabs(party.Slots()[0].hp - hpBeforeDodge) < 0.01f,
          "Dodge-Roll i-frames evade Crimson Unblockable Slam");
}

void TestSkillTreeThreeBranches() {
    ec::SkillTree tree;
    int sp = 12; // Total cost of all 9 nodes = (1+1+2)*3 = 12 SP
    Check(tree.Unlock(0, sp) && tree.Unlock(1, sp) && tree.Unlock(2, sp), "Martial Mastery branch unlocks in order");
    Check(tree.Unlock(3, sp) && tree.Unlock(4, sp) && tree.Unlock(5, sp), "Arcane & Faith branch unlocks in order");
    Check(tree.Unlock(6, sp) && tree.Unlock(7, sp) && tree.Unlock(8, sp), "Rider & Beastbond branch unlocks in order");

    const ec::SkillBonuses b = tree.ComputeBonuses();
    Check(b.meleeDamageMult > 1.14f && b.parryWindowBonus >= 0.049f &&
          b.parryManaRestore >= 24.0f && b.drakeBreathDmgMult > 1.29f && b.mountStaminaMult > 1.24f,
          "All 3 SkillTree branches apply expected Martial, Arcane & Rider/Beastbond bonuses");
}

void TestCorePhase1And2Contracts() {
    const ec::MeshData ico3 = ec::ProceduralMesh::BuildLoopIcosphere(1.0f, 3, WHITE, ec::ProceduralMesh::kMatSkin);
    Check(!ico3.Empty() && ico3.TriangleCount() == 1280 && ico3.ValidateGeometry(0.05f),
          "Loop icosphere subdiv=3 valid (1280 tris)");

    Check(ec::GetAllHeroClasses().size() == 6, "All 6 playable chibi classes present");

    ec::PlayerInputFrame src{};
    src.tick = 99u; src.classId = 2u; src.actionBits = ec::ACT_PARRY_TAP | ec::ACT_DODGE;
    uint8_t wire[20]{};
    src.Serialize(wire);
    const ec::PlayerInputFrame dst = ec::PlayerInputFrame::Deserialize(wire);
    Check(dst.tick == 99u && dst.classId == 2u && dst.actionBits == src.actionBits,
          "20-byte PlayerInputFrame serialization round-trip exact");
}

void TestPhase4OpenWorldVillagesAndStronghold() {
    ec::WorldGen w1, w2;
    w1.InitLayout(ec::WORLD_SEED);
    w2.InitLayout(ec::WORLD_SEED);
    const float h1 = w1.SampleHeight(120.0f, -240.0f);
    const float h2 = w2.SampleHeight(120.0f, -240.0f);
    Check(std::fabs(h1 - h2) < 1e-5f, "4 km WorldGen heightfield is deterministic across runs");

    ec::SettlementBuilder sb;
    sb.BuildLayout(w1);
    ec::CampBuilder cb;
    cb.BuildLayout(w1, sb);
    w1.FinalizeLayout();

    Check(sb.Settlements().size() == 9, "SettlementBuilder generates exactly 9 villages across 3 tiers");
    int hamlets = 0, markets = 0, hubs = 0;
    for (const auto& s : sb.Settlements()) {
        if (s.tier == ec::SettlementTier::SmallHamlet) ++hamlets;
        else if (s.tier == ec::SettlementTier::MediumMarket) ++markets;
        else ++hubs;
    }
    Check(hamlets == 4 && markets == 3 && hubs == 2,
          "Village tier breakdown exact: 4 Hamlets, 3 Market Villages, 2 Major Hubs");
    Check(w1.Bridges().size() >= 1, "River/road crossings auto-generate stone bridges");
    Check(cb.StrongholdCampId() >= 0, "Full multi-courtyard Ashfang Stronghold built");

    // Verify distance-scaled camp tiers & Warlord Malakor inside Stronghold
    bool foundMalakor = false;
    int maxOuterTier = -1, maxPerimTier = -1;
    for (const auto& c : cb.Camps()) {
        for (const auto& sp : c.spawns) {
            if (sp.tier == static_cast<int>(ec::AshfangTier::WarlordMalakor)) foundMalakor = true;
            if (c.zone == ec::CampZone::OuterScout && sp.tier > maxOuterTier) maxOuterTier = sp.tier;
            if (c.zone == ec::CampZone::PerimeterWarCamp && sp.tier > maxPerimTier) maxPerimTier = sp.tier;
        }
    }
    Check(foundMalakor, "Warlord Malakor (Tier 6 boss) spawns inside Stronghold Inner Keep");
    Check(maxPerimTier >= maxOuterTier && maxPerimTier >= 3,
          "Distance-scaled camps escalate enemy tiers closer to Ashfang Stronghold");
}

void TestPhase4EnemyTiersShieldBruteAndBossPhase() {
    ec::PartySession party;
    party.InitSolo(0, 0.0f, 0.0f, 2.0f, ec::kPi);
    ec::CombatSystem combat;
    combat.InitForParty(party);

    // Shield-Brute frontal light hit blocked, heavy breaks through
    ec::EnemyUnit brute = ec::EnemyAI::CreateEnemy(1, 0, ec::AshfangTier::IronhideShieldBrute, {0.0f, 0.0f, 0.0f}, 0.0f);
    Check(ec::EnemyAI::CheckShieldBruteBlock(brute, {0.0f, 0.0f, 2.0f}, false, false),
          "Ironhide Shield-Brute blocks light frontal attacks");
    Check(!ec::EnemyAI::CheckShieldBruteBlock(brute, {0.0f, 0.0f, 2.0f}, true, false),
          "Heavy attacks bypass Ironhide Shield-Brute tower shield");
    Check(!ec::EnemyAI::CheckShieldBruteBlock(brute, {0.0f, 0.0f, -2.0f}, false, false),
          "Flanking attacks bypass Ironhide Shield-Brute tower shield");

    // Warlord Malakor Phase 1 -> Phase 2 Ember Fury at <= 50% HP
    ec::EnemyUnit boss = ec::EnemyAI::CreateEnemy(2, 1, ec::AshfangTier::WarlordMalakor, {0.0f, 0.0f, 0.0f}, 0.0f);
    Check(boss.bossPhase == 1 && !ec::EnemyAI::CheckMalakorPhaseTransition(boss),
          "Warlord Malakor starts in Phase 1");
    boss.hp = boss.maxHp * 0.48f;
    Check(ec::EnemyAI::CheckMalakorPhaseTransition(boss) && boss.bossPhase == 2 && boss.enraged,
          "Warlord Malakor enters Phase 2 Ember Fury below 50% HP");
}

void TestPhase5NpcsQuestsForgingPotionsAndTriangulation() {
    ec::WorldGen w;
    w.InitLayout(ec::WORLD_SEED);
    ec::SettlementBuilder sb;
    sb.BuildLayout(w);
    w.FinalizeLayout();

    ec::NpcManager npcs;
    npcs.BuildLayout(w, sb);
    std::set<int> archSeen;
    for (const auto& u : npcs.Npcs()) archSeen.insert(static_cast<int>(u.archetype));
    Check(archSeen.size() == 6, "All 6 chibi quest-giving NPC archetypes populated across world");

    ec::VengeanceStoryManager story;
    story.Init();
    story.SyncNpcBeacons(npcs);

    // Accept & complete Quest 0 (Clear Outer Camp) -> TurnIn rewards Clue 0 + Gold + XP
    Check(story.AcceptQuest(0), "Can accept Elder's Clear Outer Camp quest");
    story.OnCampCleared(ec::CampZone::OuterScout);
    const ec::QuestState* q0 = story.FindQuestById(0);
    Check(q0 && q0->status == ec::QuestStatus::ReadyToTurnIn, "Clearing Outer Camp marks Elder quest ReadyToTurnIn");
    int xpGranted = 0;
    story.TurnInQuest(0, xpGranted);
    Check(xpGranted > 0 && story.CollectedClueCount() >= 1, "Turning in quest grants XP, Gold & Clue Relic");

    // Blacksmith Weapon Forging (Tier I -> II)
    story.AddGold(200);
    story.AddBlueprints(1);
    std::string forgeMsg;
    Check(story.ForgeUpgradeWeapon(ec::WeaponId::BroadswordAndShield, forgeMsg) &&
          story.GetWeaponForgeTier(ec::WeaponId::BroadswordAndShield) == 2 &&
          story.GetWeaponForgeDamageMult(ec::WeaponId::BroadswordAndShield) > 1.15f,
          "Blacksmith upgrades equipped weapon Tier I -> II with damage bonus");

    // Herbalist Q Potion Upgrade & Drink
    std::string potMsg;
    Check(story.UpgradeHealingPotion(potMsg) && story.MaxPotionCharges() == 4 && story.PotionHealAmount() >= 75.0f,
          "Herbalist upgrades Q Healing Potion capacity & potency");
    float hp = 50.0f;
    Check(story.DrinkHealingPotion(hp, 200.0f) && hp >= 124.0f, "Drinking Q potion restores upgraded HP");

    // Triangulation milestones: 3 = cone, 6 = pinpoint + Drake quest, 9 = seal broken
    while (story.CollectedClueCount() < 3) story.CollectNextUncollectedClue();
    Check(story.HasTriangulationCone() && !story.IsStrongholdPinpointed(), "3 Clues unlock NE triangulation sector cone");
    while (story.CollectedClueCount() < 6) story.CollectNextUncollectedClue();
    Check(story.IsStrongholdPinpointed() &&
          story.FindQuestById(5)->status == ec::QuestStatus::Available,
          "6 Clues pinpoint Stronghold & unlock Dragon-Keeper quest");
    while (story.CollectedClueCount() < 9) story.CollectNextUncollectedClue();
    Check(story.IsStrongholdSealBroken(), "9 Clues forge Vengeance Sigil & shatter Stronghold outer seal");

    // Defeating Warlord Malakor triggers Oakhaven Avenged epilogue
    story.OnEnemyDefeated(ec::AshfangTier::WarlordMalakor);
    Check(story.EpilogueTriggered(), "Defeating Warlord Malakor triggers Oakhaven Avenged epilogue");
}

void TestPhase7TouchControllerMultiTouch() {
    ec::TouchController tc;
    tc.SetManualOverride(true);

    // Frame 1: 3 simultaneous fingers: left thumb joystick, right camera drag, Parry tap
    std::vector<ec::TouchPointSample> f1 = {
        {1, {120.0f, 590.0f}},
        {2, {680.0f, 340.0f}},
        {3, {1280.0f - 196.0f, 720.0f - 82.0f}}
    };
    const auto o1 = tc.UpdateFromPoints(f1, 1280, 720, false, true, true, ec::FIXED_DT);
    Check(tc.JoystickTouchId() == 1 && tc.CameraTouchId() == 2 && o1.parryTapPressed && o1.blockHeld,
          "Phase7: Multi-touch independently tracks joystick, camera & parry tap");

    // Frame 2: Move left thumb up + drag camera right + hold Parry -> block continues, parryTap clears
    std::vector<ec::TouchPointSample> f2 = {
        {1, {120.0f, 535.0f}},
        {2, {720.0f, 340.0f}},
        {3, {1280.0f - 196.0f, 720.0f - 82.0f}}
    };
    const auto o2 = tc.UpdateFromPoints(f2, 1280, 720, false, true, true, ec::FIXED_DT);
    Check(o2.moveVec.y > 0.5f && std::fabs(o2.camDeltaYaw) > 0.05f && !o2.parryTapPressed && o2.blockHeld,
          "Phase7: Simultaneous joystick forward, camera orbit & sustained block hold work");

    // Frame 3: Dedicated Right Virtual Camera Stick held off-center rotates continuously
    ec::TouchController tc2;
    tc2.SetManualOverride(true);
    std::vector<ec::TouchPointSample> rs = {{10, {1280.0f - 112.0f + 36.0f, 720.0f - 376.0f}}};
    const auto rsOut = tc2.UpdateFromPoints(rs, 1280, 720, false, true, true, ec::FIXED_DT);
    Check(tc2.CamStickTouchId() == 10 && rsOut.camDeltaYaw < -0.01f,
          "Phase7: Right Virtual Camera Stick outputs continuous yaw rotation when held off-center");
}

void TestWarmDaylightFogRange() {
    const float fogAt10m = ec::SmoothStep(ec::FOG_START_DIST, ec::FOG_END_DIST, 10.0f);
    Check(ec::FOG_START_DIST < ec::FOG_END_DIST, "Fog range ordered: FOG_START_DIST < FOG_END_DIST");
    Check(fogAt10m < 0.15f, "Fog factor at 10m stays below 0.15 under default warm daylight config");
    Check(ec::FOG_START_DIST >= 100.0f && ec::FOG_END_DIST >= 600.0f,
          "Default fog distances keep foreground & midground crisp");
}

void TestAutoUpdaterSemVer() {
    Check(ec::AutoUpdater::IsNewerVersion("1.1.1", "1.1.0"), "SemVer: patch bump detected");
    Check(ec::AutoUpdater::IsNewerVersion("v1.2.0", "1.1.9"), "SemVer: v-prefixed minor bump detected");
    Check(ec::AutoUpdater::IsNewerVersion("2.0.0", "v1.9.9"), "SemVer: major bump detected");
    Check(!ec::AutoUpdater::IsNewerVersion("v1.1.0", "1.1.0"), "SemVer: equal version is not newer");
    Check(!ec::AutoUpdater::IsNewerVersion("1.0.9", "1.1.0"), "SemVer: older version is not newer");
    Check(ec::AutoUpdater::ExtractJsonStringField("{\"tag_name\":\"v1.3.2\"}", "tag_name") == "v1.3.2",
          "AutoUpdater JSON parser extracts tag_name");
    Check(ec::AutoUpdater::ExtractJsonStringField("{\"version\": \"2.0.1\"}", "version") == "2.0.1",
          "AutoUpdater JSON parser extracts version");
}

} // namespace

int main() {
    TestWeaponCatalogAndHermiteRibbon();
    TestTimedParryBlockCrimsonAndRiposte();
    TestSkillTreeThreeBranches();
    TestCorePhase1And2Contracts();
    TestPhase4OpenWorldVillagesAndStronghold();
    TestPhase4EnemyTiersShieldBruteAndBossPhase();
    TestPhase5NpcsQuestsForgingPotionsAndTriangulation();
    TestPhase7TouchControllerMultiTouch();
    TestWarmDaylightFogRange();
    TestAutoUpdaterSemVer();

    std::cout << "\nPhase 7 Test Result: " << (g_failed == 0 ? "ALL PASSED" : "FAILURES DETECTED")
              << " (" << g_failed << " failed)\n";
    return (g_failed == 0) ? 0 : 1;
}
