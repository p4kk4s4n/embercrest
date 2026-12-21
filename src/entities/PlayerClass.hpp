#pragma once

#include <array>
#include <cstdint>
#include "raylib.h"

namespace ec {

constexpr int HERO_CLASS_COUNT = 6;

enum class HeroClassId : uint8_t {
    VanguardKnight    = 0,
    DuelistStriker    = 1,
    ForestRanger      = 2,
    ElementalArcanist = 3,
    SunCleric         = 4,
    SkaldBard         = 5
};

enum class PartyRole : uint8_t {
    Tank     = 0,
    Striker  = 1,
    Scout    = 2,
    Arcanist = 3,
    Cleric   = 4,
    Bard     = 5
};

enum class HeadgearKind : uint8_t {
    None = 0,
    SilverVisoredHelm,
    EmeraldHood,
    StarryWizardHat,
    GoldenHaloCirclet,
    TealFeatheredBeret
};

enum class HairStyleKind : uint8_t {
    ShortTidy = 0,
    SpikyChestnut,
    LongBlonde,
    SoftBob
};

enum class BackGearKind : uint8_t {
    None = 0,
    AzureCape,
    CrimsonScarf,
    ArrowQuiver,
    StarryCloak,
    WhiteGoldMantle,
    ShortBardCape
};

enum class WeaponKind : uint8_t {
    Broadsword = 0,
    CurvedBlade,
    HuntingKnife,
    CrystalStaff,
    WingedMace,
    OrnateLuteWand
};

enum class OffhandKind : uint8_t {
    None = 0,
    CrestShield,
    CurvedBladeOff,
    RecurveBow,
    RadiantOrb,
    SideRapier
};

struct ChibiClassStyle {
    Color skinColor       = {255, 226, 204, 255};
    Color hairColor       = {96, 62, 42, 255};
    Color irisColor       = {54, 134, 222, 255};
    Color torsoColor      = {188, 198, 214, 255};
    Color tunicColor      = {48, 92, 168, 255};
    Color trimColor       = {245, 204, 88, 255};
    Color capeColor       = {48, 96, 188, 255};
    Color bootColor       = {78, 52, 38, 255};
    Color weaponColor     = {224, 234, 248, 255};
    Color accentGlowColor = {112, 224, 255, 255};
    float torsoMetallic   = 0.12f;
    float torsoRoughness  = 0.58f;
    bool  hasSpectacles   = false;
    bool  hasRobeSkirt    = false;
    bool  determinedBrows = false;
    HeadgearKind headgear = HeadgearKind::None;
    HairStyleKind hair    = HairStyleKind::ShortTidy;
    BackGearKind backGear = BackGearKind::None;
    WeaponKind weapon     = WeaponKind::Broadsword;
    OffhandKind offhand   = OffhandKind::None;
};

struct PlayerClassDef {
    HeroClassId id = HeroClassId::VanguardKnight;
    PartyRole role = PartyRole::Tank;
    const char* name         = "Vanguard Knight";
    const char* roleTitle    = "Tank / Defender";
    const char* shortRoleTag = "TANK";
    const char* tagline      = "";
    const char* loreBlurb    = "";

    float maxHp          = 180.0f;
    float maxStamina     = 120.0f;
    float maxMana        = 75.0f;
    float moveSpeed      = 8.6f;
    float critChance     = 0.12f;
    float guardStability = 1.0f;
    float attackSpeed    = 1.0f;

    std::array<const char*, 4> skillNames{};
    ChibiClassStyle style{};
};

const std::array<PlayerClassDef, HERO_CLASS_COUNT>& GetAllHeroClasses();
const PlayerClassDef& GetHeroClassDef(HeroClassId id);
const PlayerClassDef& GetHeroClassDef(uint8_t id);

// Selects 3 complementary D&D party teammate classes (never duplicating the leader)
std::array<HeroClassId, 3> GetComplementaryPartyClasses(HeroClassId leader);

} // namespace ec
