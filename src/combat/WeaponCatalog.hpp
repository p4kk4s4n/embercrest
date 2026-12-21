#pragma once

#include <array>
#include <cstdint>
#include "raylib.h"
#include "entities/PlayerClass.hpp"

namespace ec {

constexpr int WEAPON_COUNT = 9;

enum class WeaponId : uint8_t {
    BroadswordAndShield = 0,
    Greatsword,
    TwinCurvedSabers,
    RecurveBow,
    WingedMaceAndOrb,
    PolearmHalberd,
    CrystalStaff,
    LuteWandAndRapier,
    RunedWarHammer,
    Count
};

enum class WeaponCategory : uint8_t {
    MeleeLight = 0,
    MeleeHeavy,
    Ranged,
    Magic
};

struct WeaponDef {
    WeaponId id = WeaponId::BroadswordAndShield;
    const char* name      = "";
    const char* shortName = "";
    WeaponCategory category = WeaponCategory::MeleeLight;
    HeroClassId defaultClass = HeroClassId::VanguardKnight;

    float baseDamage    = 24.0f;
    float postureDamage = 28.0f;
    float swingSpeed    = 1.0f;
    float critBonus     = 0.0f;
    float reach         = 3.2f;
    float capsuleRadius = 1.05f;
    float bladeBaseY    = 0.22f;
    float bladeTipY     = 1.28f;

    // 3-hit light chain [0..2] + heavy finisher [3]
    std::array<float, 4> comboDurations{0.34f, 0.34f, 0.44f, 0.56f};
    std::array<float, 4> comboDmgMult{1.0f, 1.15f, 1.45f, 1.85f};
    std::array<float, 4> comboPostureMult{1.0f, 1.1f, 1.45f, 2.0f};

    Color trailCore = {148, 224, 255, 235};
    Color trailEdge = {58, 146, 248, 195};
};

const std::array<WeaponDef, WEAPON_COUNT>& GetAllWeapons();
const WeaponDef& GetWeaponDef(WeaponId id);
const WeaponDef& GetWeaponDef(uint8_t id);
WeaponId GetDefaultWeaponForClass(HeroClassId cls);

} // namespace ec
