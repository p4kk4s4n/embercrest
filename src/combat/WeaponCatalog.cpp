#include "combat/WeaponCatalog.hpp"

#include <algorithm>

namespace ec {

namespace {

std::array<WeaponDef, WEAPON_COUNT> BuildWeapons() {
    return {{
        // 0: Broadsword & Crest Shield
        {WeaponId::BroadswordAndShield, "Broadsword & Crest Shield", "Broadsword",
         WeaponCategory::MeleeLight, HeroClassId::VanguardKnight,
         26.0f, 30.0f, 1.04f, 0.04f, 3.2f, 1.05f, 0.20f, 1.28f,
         {0.32f, 0.32f, 0.42f, 0.52f}, {1.0f, 1.15f, 1.45f, 1.80f}, {1.0f, 1.15f, 1.50f, 2.05f},
         {168, 232, 255, 240}, {58, 146, 248, 200}},

        // 1: Greatsword
        {WeaponId::Greatsword, "Greatsword", "Greatsword",
         WeaponCategory::MeleeHeavy, HeroClassId::VanguardKnight,
         38.0f, 46.0f, 0.80f, 0.08f, 4.1f, 1.25f, 0.24f, 1.72f,
         {0.44f, 0.46f, 0.56f, 0.68f}, {1.15f, 1.32f, 1.68f, 2.25f}, {1.25f, 1.35f, 1.85f, 2.55f},
         {255, 236, 168, 240}, {228, 164, 58, 205}},

        // 2: Twin Curved Sabers
        {WeaponId::TwinCurvedSabers, "Twin Curved Sabers", "Twin Sabers",
         WeaponCategory::MeleeLight, HeroClassId::DuelistStriker,
         22.0f, 20.0f, 1.34f, 0.16f, 2.9f, 1.05f, 0.16f, 1.02f,
         {0.24f, 0.24f, 0.32f, 0.44f}, {0.95f, 1.12f, 1.52f, 1.95f}, {0.85f, 1.00f, 1.35f, 1.80f},
         {255, 198, 182, 240}, {224, 62, 58, 205}},

        // 3: Recurve Bow
        {WeaponId::RecurveBow, "Recurve Bow", "Recurve Bow",
         WeaponCategory::Ranged, HeroClassId::ForestRanger,
         25.0f, 22.0f, 1.16f, 0.14f, 18.0f, 0.65f, 0.0f, 0.90f,
         {0.28f, 0.28f, 0.36f, 0.48f}, {1.0f, 1.08f, 1.35f, 1.85f}, {0.85f, 0.95f, 1.25f, 1.75f},
         {198, 255, 168, 235}, {84, 198, 86, 195}},

        // 4: Winged Mace & Radiant Orb
        {WeaponId::WingedMaceAndOrb, "Winged Mace & Radiant Orb", "Winged Mace",
         WeaponCategory::Magic, HeroClassId::SunCleric,
         24.0f, 34.0f, 1.02f, 0.06f, 3.1f, 1.05f, 0.35f, 1.18f,
         {0.34f, 0.34f, 0.42f, 0.54f}, {1.0f, 1.14f, 1.42f, 1.88f}, {1.15f, 1.25f, 1.60f, 2.20f},
         {255, 244, 168, 245}, {245, 188, 56, 210}},

        // 5: Polearm Halberd
        {WeaponId::PolearmHalberd, "Polearm Halberd", "Halberd",
         WeaponCategory::MeleeHeavy, HeroClassId::VanguardKnight,
         34.0f, 40.0f, 0.88f, 0.10f, 4.6f, 1.15f, 0.65f, 1.98f,
         {0.40f, 0.42f, 0.50f, 0.62f}, {1.08f, 1.25f, 1.62f, 2.15f}, {1.18f, 1.30f, 1.75f, 2.40f},
         {178, 224, 255, 240}, {68, 128, 224, 200}},

        // 6: Crystal Staff
        {WeaponId::CrystalStaff, "Crystal Staff", "Crystal Staff",
         WeaponCategory::Magic, HeroClassId::ElementalArcanist,
         26.0f, 20.0f, 1.02f, 0.10f, 18.0f, 0.72f, 0.80f, 1.68f,
         {0.34f, 0.36f, 0.44f, 0.56f}, {1.0f, 1.15f, 1.48f, 2.05f}, {0.80f, 0.95f, 1.30f, 1.85f},
         {148, 245, 255, 245}, {76, 128, 255, 210}},

        // 7: Lute-Wand & Rapier
        {WeaponId::LuteWandAndRapier, "Lute-Wand & Rapier", "Lute & Rapier",
         WeaponCategory::Magic, HeroClassId::SkaldBard,
         23.0f, 24.0f, 1.22f, 0.12f, 3.4f, 0.95f, 0.18f, 1.15f,
         {0.28f, 0.28f, 0.36f, 0.48f}, {0.98f, 1.14f, 1.42f, 1.90f}, {0.92f, 1.08f, 1.45f, 1.95f},
         {152, 255, 232, 240}, {64, 188, 184, 200}},

        // 8: Runed War-Hammer
        {WeaponId::RunedWarHammer, "Runed War-Hammer", "War-Hammer",
         WeaponCategory::MeleeHeavy, HeroClassId::VanguardKnight,
         42.0f, 58.0f, 0.74f, 0.10f, 3.6f, 1.35f, 0.38f, 1.48f,
         {0.48f, 0.50f, 0.60f, 0.72f}, {1.20f, 1.38f, 1.78f, 2.40f}, {1.45f, 1.60f, 2.15f, 2.95f},
         {255, 218, 118, 245}, {255, 112, 38, 215}}
    }};
}

} // namespace

const std::array<WeaponDef, WEAPON_COUNT>& GetAllWeapons() {
    static const std::array<WeaponDef, WEAPON_COUNT> kWeapons = BuildWeapons();
    return kWeapons;
}

const WeaponDef& GetWeaponDef(WeaponId id) {
    return GetWeaponDef(static_cast<uint8_t>(id));
}

const WeaponDef& GetWeaponDef(uint8_t id) {
    const int idx = std::clamp(static_cast<int>(id), 0, WEAPON_COUNT - 1);
    return GetAllWeapons()[static_cast<size_t>(idx)];
}

WeaponId GetDefaultWeaponForClass(HeroClassId cls) {
    switch (cls) {
        case HeroClassId::VanguardKnight:    return WeaponId::BroadswordAndShield;
        case HeroClassId::DuelistStriker:    return WeaponId::TwinCurvedSabers;
        case HeroClassId::ForestRanger:      return WeaponId::RecurveBow;
        case HeroClassId::ElementalArcanist: return WeaponId::CrystalStaff;
        case HeroClassId::SunCleric:         return WeaponId::WingedMaceAndOrb;
        case HeroClassId::SkaldBard:         return WeaponId::LuteWandAndRapier;
    }
    return WeaponId::BroadswordAndShield;
}

} // namespace ec
